// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// The DirectSound driver of Westwood's audio library in game.exe 1.006
// ("Direct Sound Driver V2.0", table 0x007CCE20): the primary buffer,
// one streaming secondary buffer per channel, the mixer that refills
// them, and the PCM and IMA ADPCM decoders. File name inferred.
//
// There is no software mix: each playing channel owns a looping 16-bit
// PCM buffer of four frames (a frame is 0.24 s of output, rounded up to
// 1 KB). The mixer finds how many frames the play cursor has passed
// since its last pass and decodes that many frames of the channel's data
// into them (Lock, decode, Unlock). The data comes from the channel in
// pieces (Data/DataSize): a whole audio.bag sample, or the stream's ring
// piece by piece (Get_More_Data / Data_Done).
//
// Port: the buffers hold little-endian bytes as on Windows (the decoders
// write them byte by byte); Platform/dsound.cpp swaps them for the Sound
// Manager on Unlock. The mixer thread (0x004094D0, every 33 ms) is a
// background task of the message pump and of Sleep (Audio.h).

#include "Audio.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

#include <windows.h>
#include <dsound.h>

#include "ra2_platform.h"

extern HWND MainWindow;

// The driver's data of one channel (0x0040A180, 0xE0 bytes).
struct DSChannelClass {
    AudioChannelClass *Channel;       // +0x00
    int Pending;                      // +0x08 decoded bytes not played yet
    int LastFrame;                    // +0x0C the frame the play cursor was in
    long long LastTime;               // +0x10
    long long Elapsed;                // +0x18
    unsigned char *DataStart;         // +0x20
    int DataStartSize;                // +0x24
    unsigned char *Source;            // +0x28 the data being decoded
    int SourceLeft;                   // +0x2C -1: the channel has no more
    int WriteOffset;                  // +0x30 where the next refill writes
    DWORD WriteCursor;                // +0x34
    int WriteLeft;                    // +0x38 to the end of the buffer
    int MinRefill;                    // +0x40
    AudioFormat Format;               // +0x44 the source format
    IDirectSoundBuffer *Buffer;       // +0x64
    int BufferBytes;                  // +0x68
    int FrameBytes;                   // +0x6C
    // The decoder (+0x70): PCM copy or IMA ADPCM.
    bool (*Decode)(DSChannelClass *ds, unsigned char *out, int *out_bytes, unsigned char const *in,
                   int *in_bytes);
    unsigned char *Block;             // +0x7C an IMA block as it comes in
    int BlockFill;
    int BlockCapacity;                // +0x88
    unsigned char *Output;            // +0x90 the decoded block, little-endian
    int OutputLength;                 // +0x94
    int OutputUsed;
    int OutputCapacity;               // +0x9C
    int Channels;                     // +0xA4
    bool Holding;                     // +0xA8 the decoder holds data
    int BlockSize;                    // +0xAC
    int Predictor[2];                 // +0xB4 per channel
    int Index[2];
    bool DataDoneCalled;              // +0xCC
    int Refills, FramesPlayed;        // +0xD0, +0xD4
    int Deferred;                     // port (Phase 8): prefill bytes left for the mixer passes
};

namespace {

IDirectSound *DirectSoundObject = 0;       // 0x008315AC
IDirectSoundBuffer *PrimaryBuffer = 0;     // 0x008315B0
AudioDeviceClass *DriverDevice = 0;        // 0x00831580
int DriverRefs = 0;                        // 0x00831588
bool MixerRunning = false;                 // 0x008315A8
const unsigned MixerPeriod = 0x21;         // 0x00831570

// 0x007CCE48: hundredths of a dB for a volume of i % (i = 0..100),
// 1000 * log2(i / 100) rounded, -10000 for silence. Computed here (the
// formula matches all 101 entries of the exe's table).
int DecibelTable[101];

void Init_Decibel_Table(void)
{
    if (DecibelTable[100] == 0 && DecibelTable[0] == -10000)
        return;
    DecibelTable[0] = -10000;
    for (int i = 1; i <= 100; i++)
        DecibelTable[i] = (int)floor(1000.0 * log(i / 100.0) / log(2.0) + 0.5);
}

// The standard IMA ADPCM tables (0x007CCFE0 index, 0x007CD020 steps).
const int ImaIndexTable[16] = {-1, -1, -1, -1, 2, 4, 6, 8, -1, -1, -1, -1, 2, 4, 6, 8};
const int ImaStepTable[89] = {
    7, 8, 9, 10, 11, 12, 13, 14, 16, 17, 19, 21, 23, 25, 28, 31, 34, 37, 41, 45, 50, 55, 60, 66, 73, 80, 88,
    97, 107, 118, 130, 143, 157, 173, 190, 209, 230, 253, 279, 307, 337, 371, 408, 449, 494, 544, 598, 658,
    724, 796, 876, 963, 1060, 1166, 1282, 1411, 1552, 1707, 1878, 2066, 2272, 2499, 2749, 3024, 3327, 3660,
    4026, 4428, 4871, 5358, 5894, 6484, 7132, 7845, 8630, 9493, 10442, 11487, 12635, 13899, 15289, 16818,
    18500, 20350, 22385, 24623, 27086, 29794, 32767};

inline void Put_LE16(unsigned char *p, int value)
{
    p[0] = (unsigned char)value;
    p[1] = (unsigned char)(value >> 8);
}

// game.exe 0x0040ABF0: one nibble.
int Ima_Nibble(unsigned nibble, int &predictor, int &index)
{
    int step = ImaStepTable[index];
    int diff = step >> 3;
    if (nibble & 1)
        diff += step >> 2;
    if (nibble & 2)
        diff += step >> 1;
    if (nibble & 4)
        diff += step;
    if (nibble & 8)
        diff = -diff;
    predictor += diff;
    if (predictor > 0x7FFF)
        predictor = 0x7FFF;
    else if (predictor < -0x8000)
        predictor = -0x8000;
    index += ImaIndexTable[nibble & 0xF];
    if (index < 0)
        index = 0;
    else if (index > 88)
        index = 88;
    return predictor;
}

// Port (perf, m6.5): Ima_Nibble as tables, the same results. The step's
// difference for the three magnitude bits (ImaDiff[index][nibble & 7]) and
// the next index for each nibble (ImaNext[index][nibble]) are built once;
// Ima_Tables_Check compares them with Ima_Nibble for every index, nibble
// and a spread of predictors (debug builds, at the first device open).
int ImaDiff[89][8];
unsigned char ImaNext[89][16];
bool ImaTablesBuilt = false;

void Ima_Build_Tables(void)
{
    if (ImaTablesBuilt)
        return;
    for (int index = 0; index < 89; index++) {
        int step = ImaStepTable[index];
        for (int n = 0; n < 8; n++) {
            int diff = step >> 3;
            if (n & 1)
                diff += step >> 2;
            if (n & 2)
                diff += step >> 1;
            if (n & 4)
                diff += step;
            ImaDiff[index][n] = diff;
        }
        for (int n = 0; n < 16; n++) {
            int next = index + ImaIndexTable[n];
            ImaNext[index][n] = (unsigned char)(next < 0 ? 0 : (next > 88 ? 88 : next));
        }
    }
    ImaTablesBuilt = true;
#ifdef RA2_DEBUG_BUILD
    static int const predictors[] = {-32768, -30000, -1000, -1, 0, 1, 1000, 30000, 32767};
    for (int index = 0; index < 89; index++)
        for (int n = 0; n < 16; n++)
            for (unsigned p = 0; p < sizeof(predictors) / sizeof(predictors[0]); p++) {
                int ref_pred = predictors[p], ref_index = index;
                Ima_Nibble((unsigned)n, ref_pred, ref_index);
                int pred = predictors[p] + ((n & 8) ? -ImaDiff[index][n & 7] : ImaDiff[index][n & 7]);
                pred = pred > 0x7FFF ? 0x7FFF : (pred < -0x8000 ? -0x8000 : pred);
                if (pred != ref_pred || ImaNext[index][n] != ref_index) {
                    RA2LogAlways("audio: IMA table mismatch at index %d nibble %d", index, n);
                    return;
                }
            }
#else
    (void)&Ima_Nibble;  // the reference stays for the debug check
#endif
}

// game.exe 0x0040A990: one IMA block (Microsoft layout): per channel a
// header (s16 first sample, u8 step index <= 88, u8 0), then groups of
// four bytes per channel, eight nibbles each, low nibble first. Port: the
// predictor and index stay in registers for a whole block (the byte
// stores could alias the DSChannelClass fields otherwise).
bool Ima_Decode_Block(DSChannelClass *ds, int length)
{
    unsigned char const *in = ds->Block;
    int channels = ds->Channels;
    unsigned char *out = ds->Output;
    ds->OutputLength = 0;
    ds->OutputUsed = 0;
    if (length < channels * 4)
        return false;
    for (int c = 0; c < channels; c++) {
        int sample = (short)(in[0] | (in[1] << 8));
        if (in[2] > 88 || in[3] != 0)
            return false;
        ds->Predictor[c] = sample;
        ds->Index[c] = in[2];
        Put_LE16(out, sample);
        out += 2;
        in += 4;
        length -= 4;
    }
    int groups = length / (4 * channels);
    int stride = channels * 2;
    for (int c = 0; c < channels; c++) {
        int predictor = ds->Predictor[c];
        int index = ds->Index[c];
        unsigned char const *from = in + c * 4;
        unsigned char *to = out + c * 2;
        for (int g = 0; g < groups; g++) {
            for (int i = 0; i < 4; i++) {
                unsigned byte = from[i];
                for (int half = 0; half < 2; half++) {
                    unsigned nibble = half == 0 ? (byte & 0xF) : (byte >> 4);
                    int diff = ImaDiff[index][nibble & 7];
                    predictor += (nibble & 8) ? -diff : diff;
                    if (predictor > 0x7FFF)
                        predictor = 0x7FFF;
                    else if (predictor < -0x8000)
                        predictor = -0x8000;
                    index = ImaNext[index][nibble];
                    to[0] = (unsigned char)predictor;
                    to[1] = (unsigned char)(predictor >> 8);
                    to += stride;
                }
            }
            from += 4 * channels;
        }
        ds->Predictor[c] = predictor;
        ds->Index[c] = index;
    }
    out += groups * 16 * channels;
    length -= groups * 4 * channels;
    ds->OutputLength = (int)(out - ds->Output);
    return length == 0;
}

// game.exe 0x00409CB0: PCM, copied.
bool Decode_PCM(DSChannelClass *ds, unsigned char *out, int *out_bytes, unsigned char const *in, int *in_bytes)
{
    (void)ds;
    if (in == 0) {
        *out_bytes = 0;
        return true;
    }
    int bytes = *out_bytes < *in_bytes ? *out_bytes : *in_bytes;
    memcpy(out, in, bytes);
    *out_bytes = bytes;
    *in_bytes = bytes;
    return true;
}

// game.exe 0x00409D00: IMA ADPCM. The input is collected into whole
// blocks (a NULL input decodes what a last, short block has), each block
// is decoded, and its samples go out as far as there is room. (The exe
// writes this as a four-state machine.)
bool Decode_IMA(DSChannelClass *ds, unsigned char *out, int *out_bytes, unsigned char const *in, int *in_bytes)
{
    int room = *out_bytes, produced = 0;
    int have = in != 0 ? *in_bytes : 0, used = 0;
    if (ds->Output == 0 || ds->Block == 0)
        return false;
    for (;;) {
        int left = ds->OutputLength - ds->OutputUsed;
        if (left > 0) {
            int bytes = left < room - produced ? left : room - produced;
            if (bytes == 0)
                break;
            memcpy(out + produced, ds->Output + ds->OutputUsed, bytes);
            ds->OutputUsed += bytes;
            produced += bytes;
            continue;
        }
        if (in != 0) {
            int bytes = ds->BlockSize - ds->BlockFill;
            if (bytes > have - used)
                bytes = have - used;
            memcpy(ds->Block + ds->BlockFill, in + used, bytes);
            ds->BlockFill += bytes;
            used += bytes;
            if (ds->BlockFill < ds->BlockSize)
                break;  // more input needed
        } else if (ds->BlockFill == 0) {
            break;
        }
        int length = ds->BlockFill;
        ds->BlockFill = 0;
        if (!Ima_Decode_Block(ds, length) && ds->OutputLength == 0)
            return false;
    }
    ds->Holding = ds->BlockFill > 0 || ds->OutputUsed < ds->OutputLength;
    *out_bytes = produced;
    if (in_bytes != 0)
        *in_bytes = used;
    return true;
}

// game.exe 0x00409B60: the decoder for the channel's sample format.
void Select_Decoder(DSChannelClass *ds)
{
    AudioChannelClass *channel = ds->Channel;
    if (channel->Sample == 0)
        return;
    AudioFormat const &format = channel->Sample->Format.Size != 0 ? channel->Sample->Format : channel->Device->Format;
    ds->BlockFill = 0;
    ds->OutputLength = ds->OutputUsed = 0;
    ds->Holding = false;
    ds->Channels = format.Channels;
    ds->BlockSize = 0;
    int block = 0, output = 0;
    if (format.Type == 1) {
        ds->Decode = Decode_IMA;
        ds->BlockSize = format.BlockSize;
        block = format.BlockSize;
        output = format.BlockSize * 4 + 0x80;
    } else {
        ds->Decode = Decode_PCM;  // type 2 (decoded data) copies too (inferred)
    }
    if (ds->BlockCapacity < block) {
        free(ds->Block);
        ds->Block = (unsigned char *)malloc(block);
        ds->BlockCapacity = ds->Block != 0 ? block : 0;
    }
    if (ds->OutputCapacity < output) {
        free(ds->Output);
        ds->Output = (unsigned char *)malloc(output);
        ds->OutputCapacity = ds->Output != 0 ? output : 0;
    }
}

// The channel's next piece of data, when it has one.
void Take_Data(DSChannelClass *ds)
{
    AudioChannelClass *channel = ds->Channel;
    ds->DataDoneCalled = false;
    ds->Source = ds->DataStart = channel->Data;
    ds->SourceLeft = ds->DataStartSize = channel->DataSize;
}

// game.exe 0x004097A0: decode `bytes` into the buffer from WriteOffset
// (wrapping at its end); silence once the channel has no more data.
// False when the buffer cannot be locked or the data is bad.
bool Refill(DSChannelClass *ds, int bytes)
{
    IDirectSoundBuffer *buffer = ds->Buffer;
    AudioChannelClass *channel = ds->Channel;
    while (bytes > 0) {
        if (ds->WriteLeft < 1) {
            ds->WriteOffset = 0;
            ds->WriteLeft = ds->BufferBytes;
        }
        int want = bytes < ds->WriteLeft ? bytes : ds->WriteLeft;
        void *part1 = 0, *part2 = 0;
        DWORD size1 = 0, size2 = 0;
        HRESULT result = buffer->Lock(ds->WriteOffset, want, &part1, &size1, &part2, &size2, 0);
        for (int tries = 3; result != DS_OK; tries--) {
            if (buffer->Restore() != DS_OK) {
                RA2Log("Failed to restore buffer");
                return false;
            }
            ds->SourceLeft = 0;
            ds->Pending = 0;
            buffer->SetCurrentPosition(0);
            DWORD play = 0;
            buffer->GetCurrentPosition(&play, &ds->WriteCursor);
            ds->LastFrame = play / ds->FrameBytes;
            ds->LastTime = Audio_Get_Time();
            ds->MinRefill = ds->BufferBytes;
            DWORD write = 0;
            buffer->GetCurrentPosition(&write, &ds->WriteCursor);
            ds->WriteOffset = write;
            ds->WriteLeft = ds->BufferBytes - write;
            RA2Log("Restored buffer");
            if (tries == 0) {
                RA2Log("Failed to lock buffer");
                return false;
            }
            result = buffer->Lock(ds->WriteOffset, want, &part1, &size1, &part2, &size2, 0);
        }
        if (part2 != 0 || size1 != (DWORD)want) {
            RA2Log("Buffer management out by %d bytes", (int)size2);
            buffer->Unlock(part1, size1, part2, size2);
            return false;
        }
        unsigned char *out = (unsigned char *)part1;
        int left = want;
        while (left > 0) {
            int produced = left;
            if (ds->SourceLeft == 0) {
                ds->SourceLeft = -1;
                if (!ds->DataDoneCalled) {
                    // A whole sample is done with once (inferred for
                    // channels without a callback).
                    if (channel->Data_Done != 0) {
                        channel->Data_Done(channel);
                    } else {
                        channel->Data = 0;
                        channel->DataSize = 0;
                    }
                    ds->DataDoneCalled = true;
                }
                if (channel->DataSize == 0 && !ds->Holding && channel->Get_More_Data != 0) {
                    channel->Get_More_Data(channel);
                    if (channel->DataSize != 0)
                        Select_Decoder(ds);
                }
                if (channel->DataSize != 0)
                    Take_Data(ds);
                if (ds->SourceLeft == 0)
                    ds->SourceLeft = -1;
            }
            if (ds->SourceLeft > 0 || ds->Holding) {
                if (ds->SourceLeft < 1) {
                    if (!ds->Decode(ds, out, &produced, 0, 0)) {
                        buffer->Unlock(part1, size1, part2, size2);
                        return false;
                    }
                    ds->SourceLeft = 0;
                } else {
                    int used = ds->SourceLeft;
                    if (!ds->Decode(ds, out, &produced, ds->Source, &used)) {
                        buffer->Unlock(part1, size1, part2, size2);
                        return false;
                    }
                    ds->Source += used;
                    ds->SourceLeft -= used;
                }
                ds->Pending += produced;
            } else {
                // 0 for 16-bit data, 0x80 for 8-bit (0x18C of the device's format)
                memset(out, channel->Device->Format.Bytes == 2 ? 0 : 0x80, produced);
            }
            ds->WriteOffset += produced;
            ds->WriteLeft -= produced;
            out += produced;
            left -= produced;
        }
        buffer->Unlock(part1, size1, part2, size2);
        bytes -= want;
    }
    return true;
}

// game.exe 0x004094D0, one pass of the mixer thread: for each playing
// channel, a buffer that has stopped ends the channel; else the frames
// the play cursor passed are refilled, and the buffer stops once all
// decoded data has played. Then the levels move on and changed volumes
// go to the buffers (0x00403810).
void Mixer_Thread_Pass(void)
{
    AudioDeviceClass *device = DriverDevice;
    if (device == 0)
        return;
    long long now = Audio_Get_Time();
    for (int i = 0; i < device->ChannelCount; i++) {
        AudioChannelClass *channel = device->Channels[i];
        if (!(channel->Flags & 1) || (channel->Flags & 2))
            continue;
        DSChannelClass *ds = channel->Driver;
        DWORD status = 0;
        if (ds->Buffer == 0 || ds->Buffer->GetStatus(&status) != DS_OK || !(status & DSBSTATUS_PLAYING)) {
            if (ds->Buffer != 0)
                ds->Buffer->Stop();
            channel->Flags &= ~1u;
            if (channel->Stopped != 0)
                channel->Stopped(channel);
            continue;
        }
        ds->Elapsed = now - ds->LastTime;
        ds->LastTime = now;
        // Port (Phase 8): the rest of the start's prefill, one frame per
        // pass, before the frames the play cursor passed (the writes stay
        // in buffer order).
        if (ds->Deferred > 0) {
            int bytes = ds->Deferred < ds->FrameBytes ? ds->Deferred : ds->FrameBytes;
            ds->Deferred -= bytes;
            if (!Refill(ds, bytes)) {
                ds->Deferred = 0;
                ds->Buffer->Stop();
                continue;
            }
        }
        DWORD play = 0;
        ds->Buffer->GetCurrentPosition(&play, &ds->WriteCursor);
        int frame = (int)(play / ds->FrameBytes);
        int passed = frame - ds->LastFrame;
        if (passed < 0)
            passed += 4;
        if (passed > 0) {
            ds->LastFrame = (ds->LastFrame + passed) & 3;
            ds->FramesPlayed += passed;
            int bytes = passed * ds->FrameBytes;
            bool ok = Refill(ds, bytes);
            if (bytes < ds->MinRefill)
                ds->MinRefill = bytes;
            ds->Pending -= bytes;
            if (ds->Pending < 1 || !ok)
                ds->Buffer->Stop();
        }
        ds->Refills++;
    }
    // The levels (0x00401080 for the eight categories, 0x00403810 for the
    // device and its channels, then 0x00401170).
    AudioAttribsClass *categories[8] = {MasterAttribs, VoiceAttribs, ScoreAttribs, SoundAttribs,
                                        Attribs5, Attribs6, Attribs7, Attribs8};
    for (int i = 0; i < 8; i++)
        if (categories[i] != 0)
            categories[i]->Update();
    device->Master.Update();
    for (int i = 0; i < device->ChannelCount; i++) {
        AudioChannelClass *channel = device->Channels[i];
        channel->Attribs.Update();
        if ((channel->Flags & 3) == 1 &&
            (channel->Final_Volume() != channel->MixedVolume || channel->Attribs.Pan.Value() != channel->MixedPan ||
             channel->Attribs.Pitch.Changed()))
            DS_Channel_Update(channel);
        channel->Attribs.Clear_Changed();
    }
    for (int i = 0; i < 8; i++)
        if (categories[i] != 0)
            categories[i]->Clear_Changed();
    device->Master.Clear_Changed();
}

} // namespace

// game.exe 0x00409390: DirectSound (DSSCL_PRIORITY on the main window);
// the first open starts the mixer thread (CreateThread 0x004094D0, stack
// 0x1000, THREAD_PRIORITY_TIME_CRITICAL, every 0x21 ms). Port: the mixer
// is a background task (Audio.h).
bool DS_Driver_Open(void)
{
    if (DirectSoundCreate(0, &DirectSoundObject, 0) != DS_OK) {
        DirectSoundObject = 0;
        return false;
    }
    DirectSoundObject->SetCooperativeLevel(MainWindow, DSSCL_PRIORITY);
    Init_Decibel_Table();
    if (!MixerRunning) {
        DriverRefs = 0;
        if (!RA2AddBackgroundTask(Mixer_Thread_Pass, MixerPeriod))
            return false;
        DriverRefs++;
        MixerRunning = true;
    } else {
        DriverRefs++;
    }
    return true;
}

// game.exe 0x00409F10
void DS_Driver_Close(void)
{
    if (DirectSoundObject != 0) {
        DirectSoundObject->Release();
        DirectSoundObject = 0;
    }
    if (MixerRunning && --DriverRefs <= 0) {
        DriverRefs = 0;
        RA2RemoveBackgroundTask(Mixer_Thread_Pass);
        MixerRunning = false;
    }
}

// game.exe 0x00409FB0: the primary buffer in the device's format
// (22050 Hz 16-bit stereo), playing, so DirectSound mixes at that rate.
bool DS_Device_Open(AudioDeviceClass *device)
{
    Ima_Build_Tables();  // port (perf, m6.5)
    DriverDevice = device;
    DSBUFFERDESC desc;
    memset(&desc, 0, sizeof(desc));
    desc.dwSize = sizeof(desc);
    desc.dwFlags = DSBCAPS_PRIMARYBUFFER;
    if (DirectSoundObject == 0 || DirectSoundObject->CreateSoundBuffer(&desc, &PrimaryBuffer, 0) != DS_OK) {
        PrimaryBuffer = 0;
        DriverDevice = 0;
        return false;
    }
    WAVEFORMATEX format;
    memset(&format, 0, sizeof(format));
    format.wFormatTag = WAVE_FORMAT_PCM;
    format.nChannels = (WORD)device->Format.Channels;
    format.nSamplesPerSec = device->Format.Rate;
    format.wBitsPerSample = (WORD)(device->Format.Bytes * 8);
    format.nBlockAlign = (WORD)(format.nChannels * format.wBitsPerSample / 8);
    format.nAvgBytesPerSec = format.nSamplesPerSec * format.nBlockAlign;
    if (PrimaryBuffer->SetFormat(&format) != DS_OK)
        RA2Log("Unable to set the desired primary format");
    DSCAPS caps;
    memset(&caps, 0, sizeof(caps));
    caps.dwSize = 0x60;
    DirectSoundObject->GetCaps(&caps);
    PrimaryBuffer->Play(0, 0, DSBPLAY_LOOPING);
    return true;
}

// game.exe 0x0040A130
void DS_Device_Close(void)
{
    DriverDevice = 0;
    if (PrimaryBuffer != 0) {
        PrimaryBuffer->Stop();
        PrimaryBuffer->Release();
        PrimaryBuffer = 0;
    }
}

// game.exe 0x0040A180
bool DS_Channel_Create(AudioChannelClass *channel)
{
    DSChannelClass *ds = (DSChannelClass *)calloc(1, sizeof(DSChannelClass));
    channel->Driver = ds;
    if (ds == 0)
        return false;
    ds->Channel = channel;
    return true;
}

// game.exe 0x0040A1F0
void DS_Channel_Destroy(AudioChannelClass *channel)
{
    DSChannelClass *ds = channel->Driver;
    if (ds == 0)
        return;
    if (ds->Buffer != 0) {
        ds->Buffer->Stop();
        ds->Buffer->Release();
    }
    free(ds->Block);
    free(ds->Output);
    free(ds);
    channel->Driver = 0;
}

// game.exe 0x0040A260: a buffer for the sample's rate and channels
// (16-bit PCM after decoding; kept when the format is the same as last
// time), four frames prefilled, the levels applied, played looping.
bool DS_Channel_Start(AudioChannelClass *channel)
{
    DSChannelClass *ds = channel->Driver;
    AudioFormat const &format =
        channel->Sample != 0 && channel->Sample->Format.Size != 0 ? channel->Sample->Format : channel->Device->Format;
    if (DirectSoundObject == 0)
        return false;
    // 0x00402800: remember the format, note when it changed.
    channel->FormatChanged = memcmp(&channel->DriverFormat, &format, sizeof(format)) != 0;
    channel->DriverFormat = format;
    if (ds->Buffer == 0 || ds->Format.Channels != format.Channels || ds->Format.Rate != format.Rate ||
        ds->Format.Bytes != format.Bytes) {
        if (ds->Buffer != 0) {
            ds->Buffer->Release();
            ds->Buffer = 0;
        }
        ds->Format = format;
        WAVEFORMATEX wave;
        memset(&wave, 0, sizeof(wave));
        wave.wFormatTag = WAVE_FORMAT_PCM;
        wave.nChannels = (WORD)format.Channels;
        wave.nSamplesPerSec = format.Rate;
        wave.nBlockAlign = (WORD)(format.Bytes * format.Channels);
        wave.nAvgBytesPerSec = wave.nBlockAlign * format.Rate;
        wave.wBitsPerSample = (WORD)(format.Bytes * 8);
        ds->FrameBytes = (int)(((wave.nAvgBytesPerSec * 3 / 100) * 8 + 0x3FF) >> 10 << 10);
        RA2Log("Sound frame size = %d bytes", ds->FrameBytes);
        DSBUFFERDESC desc;
        memset(&desc, 0, sizeof(desc));
        desc.dwSize = sizeof(desc);
        desc.dwFlags = DSBCAPS_CTRLVOLUME | DSBCAPS_CTRLPAN | DSBCAPS_CTRLFREQUENCY | DSBCAPS_LOCSOFTWARE;
        desc.dwBufferBytes = ds->FrameBytes * 4;
        desc.lpwfxFormat = &wave;
        if (DirectSoundObject->CreateSoundBuffer(&desc, &ds->Buffer, 0) != DS_OK) {
            ds->Buffer = 0;
            RA2Log("Failed to create playback buffer");
            return false;
        }
        ds->BufferBytes = desc.dwBufferBytes;
        RA2Log("Sound buffer size = %d bytes", ds->BufferBytes);
    }
    ds->SourceLeft = 0;
    ds->Pending = 0;
    ds->Buffer->SetCurrentPosition(0);
    DWORD play = 0;
    ds->Buffer->GetCurrentPosition(&play, &ds->WriteCursor);
    ds->LastFrame = play / ds->FrameBytes;
    ds->LastTime = Audio_Get_Time();
    ds->MinRefill = ds->BufferBytes;
    DWORD write = 0;
    ds->Buffer->GetCurrentPosition(&write, &ds->WriteCursor);
    ds->WriteOffset = write;
    ds->WriteLeft = ds->BufferBytes - write;
    ds->Refills = ds->FramesPlayed = 0;
    Select_Decoder(ds);
    Take_Data(ds);
    // Port (Phase 8): the exe prefills all four frames (~1 s of sound) here.
    // When many sounds start in one game frame that decoding piled up
    // (audio 9.9 ms in slow frames on the PowerBook, docs/findings.md "A
    // busy battle on the PowerBook"); the first two frames are decoded now,
    // the other two by the next mixer passes (33 ms apart), long before the
    // play cursor reaches them (0.48 s). The same samples play.
    ds->Deferred = ds->BufferBytes - 2 * ds->FrameBytes;
    if (!Refill(ds, ds->BufferBytes - ds->Deferred)) {
        RA2Log("Failed to prefill buffer");
        return false;
    }
    DS_Channel_Update(channel);
    if (ds->Buffer->Play(0, 0, DSBPLAY_LOOPING) != DS_OK) {
        RA2Log("Failed to start playback");
        return false;
    }
    return true;
}

// game.exe 0x0040A530
void DS_Channel_Stop(AudioChannelClass *channel)
{
    DSChannelClass *ds = channel->Driver;
    if (ds != 0 && ds->Buffer != 0)
        ds->Buffer->Stop();
}

// game.exe 0x0040A570
void DS_Channel_Pause(AudioChannelClass *channel)
{
    DS_Channel_Stop(channel);
}

// game.exe 0x0040A590
void DS_Channel_Resume(AudioChannelClass *channel)
{
    DSChannelClass *ds = channel->Driver;
    if (ds != 0 && ds->Buffer != 0)
        ds->Buffer->Play(0, 0, DSBPLAY_LOOPING);
}

// game.exe 0x0040A5C0
bool DS_Channel_Is_Playing(AudioChannelClass *channel)
{
    DSChannelClass *ds = channel->Driver;
    DWORD status = 0;
    if (ds == 0 || ds->Buffer == 0 || ds->Buffer->GetStatus(&status) != DS_OK)
        return false;
    return (status & DSBSTATUS_PLAYING) != 0;
}

// game.exe 0x0040A5F0: volume and pan through the decibel table (pan
// 0x2000 is the centre; the quieter side drops by the mirrored entry),
// the frequency from the pitch level.
void DS_Channel_Update(AudioChannelClass *channel)
{
    DSChannelClass *ds = channel->Driver;
    if (ds == 0 || ds->Buffer == 0)
        return;
    int volume = channel->Final_Volume();
    int index = volume * 25 >> 12;
    if (index > 100)
        index = 100;
    if (index < 0)
        index = 0;
    ds->Buffer->SetVolume(DecibelTable[index]);
    int pan = channel->Attribs.Pan.Value();
    int side = (pan * 25 >> 11) - 100;
    if (side > 100)
        side = 100;
    if (side < -100)
        side = -100;
    if (side < 0)
        ds->Buffer->SetPan(DecibelTable[100 + side]);
    else
        ds->Buffer->SetPan(-DecibelTable[100 - side]);
    ds->Buffer->SetFrequency(channel->Attribs.Frequency(ds->Format.Rate));
    channel->MixedVolume = volume;
    channel->MixedPan = pan;
}

// game.exe 0x0040A6C0
IDirectSound *Audio_Direct_Sound(void)
{
    return DirectSoundObject;
}

// game.exe 0x0040A6E0 (__fastcall rate, bits; stack channels): the
// primary format for a movie (Play_Movie: 44100 Hz 16-bit stereo).
void Audio_Set_Primary_Format(int rate, int bits, int channels)
{
    if (PrimaryBuffer == 0)
        return;
    WAVEFORMATEX format;
    memset(&format, 0, sizeof(format));
    format.wFormatTag = WAVE_FORMAT_PCM;
    format.nChannels = (WORD)channels;
    format.nSamplesPerSec = rate;
    format.wBitsPerSample = (WORD)bits;
    format.nBlockAlign = (WORD)(channels * bits / 8);
    format.nAvgBytesPerSec = rate * format.nBlockAlign;
    PrimaryBuffer->Stop();
    PrimaryBuffer->SetFormat(&format);
    PrimaryBuffer->Play(0, 0, DSBPLAY_LOOPING);
}

// game.exe 0x0040A770: back to the device's format.
void Audio_Restore_Primary_Format(void)
{
    if (PrimaryBuffer != 0 && Audio_Is_Enabled() && AudioDevice != 0)
        Audio_Set_Primary_Format(AudioDevice->Format.Rate, AudioDevice->Format.Bytes * 8, AudioDevice->Format.Channels);
}
