// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// The WAV streams of Westwood's audio library in game.exe 1.006: music
// (ThemeClass's "Music Stream"), EVA speech and taunts. A stream owns a
// channel and a ring of N ms of the file's data; the stream thread
// (0x004075B0, every 1000 ms) tops the ring up from the file, the
// channel takes the data from the ring piece by piece. File name
// inferred.
//
// Port: the stream thread is a background task of the message pump and
// of Sleep (Audio.h). The ring is a plain byte ring sized when a WAV
// starts (the exe's stream buffer 0x00408710..0x00409240 keeps separate
// read and write sides); the pieces handed to the channel are whole IMA
// blocks, as the decoder starts a new block with every piece.

#include "Audio.h"

#include <stdlib.h>
#include <string.h>

#include <windows.h>

#include "Ccfile.h"
#include "Rawfile.h"
#include "ra2_platform.h"

class AudioStreamClass
{
public:
    AudioStreamClass *Next;
    unsigned Flags;              // +0x0C 1 playing, 2 paused while playing, 4 reading the file
    AudioDeviceClass *Device;    // +0x10
    AudioChannelClass *Channel;  // +0x14
    unsigned BufferMs;           // +0x18
    AudioAttribsClass *Category;
    FileClass *File;             // +0x7C
    int PauseCount;              // +0x80
    int HoldCount;               // +0x88 kept by Audio_Streams_Stop_All while > 0
    AudioSampleClass Sample;     // the format the channel decodes (+0x94)
    int FileLeft;                // +0x9C data bytes still in the file
    unsigned char *Ring;
    int RingSize, ReadPos, WritePos, Count;
    int PieceSize;               // the piece the channel has
    long long LastTime;          // +0x20 the last data request or stop while playing (0x00408060)
    char Name[32];               // +0xA4 "Audio Stream" (0x00407FA0 renames it)
};

AudioStreamClass *SpeechStream = 0;  // 0x00AD095C
AudioStreamClass *TauntStream = 0;   // 0x00AD0968

namespace {

AudioStreamClass *Streams = 0;     // the list (0x004071F0 in 0x00407480)
bool StreamsRunning = false;       // 0x00831530
const unsigned StreamPeriod = 1000;  // 0x00831490
const int PieceBlocks = 16;        // port: blocks per piece

unsigned Get_LE32(unsigned char const *p)
{
    return (unsigned)p[0] | ((unsigned)p[1] << 8) | ((unsigned)p[2] << 16) | ((unsigned)p[3] << 24);
}

unsigned Get_LE16(unsigned char const *p)
{
    return (unsigned)p[0] | ((unsigned)p[1] << 8);
}

int Align(AudioStreamClass const *stream)
{
    AudioFormat const &format = stream->Sample.Format;
    if (format.Type == 1 && format.BlockSize > 0)
        return format.BlockSize;
    int frame = format.Bytes * format.Channels;
    return frame > 0 ? frame : 1;
}

// game.exe 0x00408460 (inferred): bytes of the source data for `ms`.
long Ms_To_Bytes(AudioFormat const &format, long ms)
{
    return (long)((long long)format.BytesPerSecond * ms / 1000);
}

// game.exe 0x00408EA0: up to `bytes` from the file into the ring; the
// number read, or -1 on a read error.
int Fill(AudioStreamClass *stream, int bytes)
{
    int total = 0;
    while (bytes > 0 && stream->Count < stream->RingSize) {
        int space = stream->RingSize - stream->Count;
        int contiguous = stream->RingSize - stream->WritePos;
        int want = bytes < space ? bytes : space;
        if (want > contiguous)
            want = contiguous;
        long got = stream->File->Read(stream->Ring + stream->WritePos, want);
        if (got < 0)
            return -1;
        if (got == 0)
            break;
        stream->WritePos = (stream->WritePos + (int)got) % stream->RingSize;
        stream->Count += (int)got;
        bytes -= (int)got;
        total += (int)got;
    }
    return total;
}

void Read_From_File(AudioStreamClass *stream, int bytes)
{
    if (bytes > stream->FileLeft)
        bytes = stream->FileLeft;
    int got = Fill(stream, bytes);
    if (got > 0)
        stream->FileLeft -= got;
    if (stream->FileLeft < 1 || got < 0 || (got == 0 && bytes > 0 && stream->Count < stream->RingSize))
        stream->Flags &= ~4u;
}

// game.exe 0x00407960 (inferred, the channel's +0x160): the next piece of
// the ring, whole blocks (the rest of the file's data at its end).
void Stream_Get_More_Data(AudioChannelClass *channel)
{
    AudioStreamClass *stream = (AudioStreamClass *)channel->Owner;
    if (stream != 0 && (stream->Flags & 3))
        stream->LastTime = Audio_Get_Time();
    if (stream == 0 || stream->Count == 0)
        return;
    int align = Align(stream);
    int bytes = stream->RingSize - stream->ReadPos;
    if (bytes > stream->Count)
        bytes = stream->Count;
    if (bytes > PieceBlocks * align)
        bytes = PieceBlocks * align;
    if (bytes >= align || (stream->Flags & 4))
        bytes -= bytes % align;
    if (bytes == 0)
        return;
    stream->PieceSize = bytes;
    channel->Data = stream->Ring + stream->ReadPos;
    channel->DataSize = bytes;
}

// game.exe 0x004078F0 (inferred, the channel's +0x15C): the piece has
// been decoded, its room in the ring is free again.
void Stream_Data_Done(AudioChannelClass *channel)
{
    AudioStreamClass *stream = (AudioStreamClass *)channel->Owner;
    channel->Data = 0;
    channel->DataSize = 0;
    if (stream == 0 || stream->PieceSize == 0)
        return;
    stream->ReadPos = (stream->ReadPos + stream->PieceSize) % stream->RingSize;
    stream->Count -= stream->PieceSize;
    stream->PieceSize = 0;
}

// game.exe 0x00407990 (inferred, the channel's +0x164): the channel has
// played everything.
void Stream_Stopped(AudioChannelClass *channel)
{
    AudioStreamClass *stream = (AudioStreamClass *)channel->Owner;
    if (stream != 0 && (stream->Flags & 3))
        stream->LastTime = Audio_Get_Time();
    if (stream != 0)
        stream->Flags &= ~5u;
}

// game.exe 0x004075B0, one pass of the stream thread: every stream that
// still reads its file tops its ring up.
void Stream_Thread_Pass(void)
{
    for (AudioStreamClass *stream = Streams; stream != 0; stream = stream->Next)
        if (stream->Flags & 4)
            Read_From_File(stream, stream->FileLeft);
}

void Close_File(AudioStreamClass *stream)
{
    if (stream->File != 0) {
        stream->File->Close();
        delete stream->File;
        stream->File = 0;
    }
}

} // namespace

// game.exe 0x00407480: the stream list and the stream thread
// (CreateThread 0x004075B0, priority 2, every 1000 ms). Port: a
// background task (Audio.h).
bool Audio_Streams_Init(void)
{
    Streams = 0;
    if (!RA2AddBackgroundTask(Stream_Thread_Pass, StreamPeriod))
        return false;
    StreamsRunning = true;
    return true;
}

// game.exe 0x004076B0
void Audio_Streams_Shutdown(void)
{
    while (Streams != 0)
        Audio_Stream_Destroy(Streams);
    if (StreamsRunning)
        RA2RemoveBackgroundTask(Stream_Thread_Pass);
    StreamsRunning = false;
}

// game.exe 0x00407790 (0xF8 bytes): a stream of `ms` (at least 7000) on
// a channel of `device`; NULL without a device. `category` is the level
// its volume follows (port: one pointer; music the score, speech the
// voice).
AudioStreamClass *Audio_Stream_Create(AudioDeviceClass *device, unsigned ms, AudioAttribsClass *category)
{
    if (device == 0)
        return 0;
    if (ms < 7000)
        ms = 7000;
    AudioStreamClass *stream = new AudioStreamClass;
    memset(stream, 0, sizeof(*stream));
    stream->Device = device;
    stream->Channel = device->Reserve_Channel();
    stream->BufferMs = ms;
    stream->Category = category;
    strcpy(stream->Name, "Audio Stream");
    if (stream->Channel == 0) {
        delete stream;
        return 0;
    }
    stream->Channel->Owner = stream;
    stream->Channel->Data_Done = Stream_Data_Done;
    stream->Channel->Get_More_Data = Stream_Get_More_Data;
    stream->Channel->Stopped = Stream_Stopped;
    stream->Channel->Category = category;
    stream->Next = Streams;
    Streams = stream;
    return stream;
}

// game.exe 0x004079C0
void Audio_Stream_Destroy(AudioStreamClass *stream)
{
    if (stream == 0)
        return;
    Audio_Stream_Stop(stream);
    for (AudioStreamClass **link = &Streams; *link != 0; link = &(*link)->Next) {
        if (*link == stream) {
            *link = stream->Next;
            break;
        }
    }
    if (stream->Channel != 0)
        stream->Device->Release_Channel(stream->Channel);
    Close_File(stream);
    free(stream->Ring);
    delete stream;
}

// game.exe 0x00408530 (Audio::ReadWAVFile in YRpp): the RIFF/WAVE
// header from the start of `file`; the file is left at the data. IMA
// ADPCM (tag 0x11) and PCM (tag 1).
bool Read_WAV_File(FileClass &file, AudioFormat &format, int *data_size)
{
    unsigned char header[12];
    unsigned char fmt[64];
    bool have_format = false;
    if (data_size != 0)
        *data_size = 0;
    file.Seek(0, SEEK_SET);
    if (file.Read(header, 12) != 12 || memcmp(header, "RIFF", 4) != 0 || memcmp(header + 8, "WAVE", 4) != 0)
        return false;
    unsigned char chunk[8];
    while (file.Read(chunk, 8) == 8) {
        unsigned size = Get_LE32(chunk + 4);
        if (memcmp(chunk, "fmt ", 4) == 0) {
            memset(fmt, 0, sizeof(fmt));
            unsigned keep = size < sizeof(fmt) ? size : sizeof(fmt);
            if (file.Read(fmt, keep) != (long)keep)
                return false;
            if (size > keep)
                file.Seek(size - keep, SEEK_CUR);
            have_format = true;
        } else if (memcmp(chunk, "data", 4) == 0) {
            if (data_size != 0)
                *data_size = (int)size;
            if (!have_format)
                return false;
            unsigned tag = Get_LE16(fmt);
            if (tag == 0x11) {
                format.Type = 1;
                format.BlockSize = (int)Get_LE16(fmt + 12);
                format.Bytes = 2;
            } else if (tag == 1) {
                format.Type = 0;
                format.Bytes = (int)(Get_LE16(fmt + 14) >> 3);
            } else {
                return false;
            }
            format.Channels = (int)Get_LE16(fmt + 2);
            format.Rate = (int)Get_LE32(fmt + 4);
            format.Size = 4;
            Audio_Format_Update(format);
            return true;
        } else {
            file.Seek(size, SEEK_CUR);
        }
    }
    return false;
}

// game.exe 0x00408480: the length of `bytes` of data in ms.
long Audio_Format_Bytes_To_Ms(AudioFormat const &format, long bytes)
{
    if (format.BytesPerSecond == 0)
        return 0;
    return (long)((long long)bytes * 1000 / format.BytesPerSecond);
}

// game.exe 0x00407A90 (AudioStream::PlayWAV): `name` as a loose file
// (unless `from_mix`) or from the archives; the ring filled with the
// first 4 s, the channel started, the stream thread reads the rest.
bool Audio_Stream_Play_WAV(AudioStreamClass *stream, char const *name, bool from_mix)
{
    if (stream == 0)
        return false;
    Audio_Stream_Stop(stream);
    Close_File(stream);
    if (!from_mix) {
        stream->File = new RawFileClass(name);
        if (!stream->File->Is_Available()) {
            delete stream->File;
            stream->File = 0;
        }
    }
    if (stream->File == 0)
        stream->File = new CCFileClass(name);
    if (!stream->File->Is_Available() || !stream->File->Open(READ)) {
        delete stream->File;
        stream->File = 0;
        return false;
    }
    AudioFormat &format = stream->Sample.Format;
    Audio_Format_Clear(format);
    if (!Read_WAV_File(*stream->File, format, &stream->FileLeft)) {
        Close_File(stream);
        return false;
    }
    int align = Align(stream);
    int ring = (int)Ms_To_Bytes(format, stream->BufferMs);
    ring -= ring % align;
    if (ring < 2 * PieceBlocks * align)
        ring = 2 * PieceBlocks * align;
    if (ring != stream->RingSize) {
        free(stream->Ring);
        stream->Ring = (unsigned char *)malloc(ring);
        stream->RingSize = stream->Ring != 0 ? ring : 0;
    }
    if (stream->Ring == 0) {
        Close_File(stream);
        return false;
    }
    stream->ReadPos = stream->WritePos = stream->Count = stream->PieceSize = 0;
    stream->Flags |= 4;
    // The first fill: the longer of twice the channel's latency (0x1B0)
    // and four stream periods, at least 4000 ms.
    Read_From_File(stream, (int)Ms_To_Bytes(format, 4000));
    stream->Sample.Data = 0;
    stream->Sample.Size = 0;
    AudioChannelClass *channel = stream->Channel;
    channel->Owner = stream;
    channel->Data_Done = Stream_Data_Done;
    channel->Get_More_Data = Stream_Get_More_Data;
    channel->Stopped = Stream_Stopped;
    channel->Category = stream->Category;
    channel->Attribs.Volume.Set(0x4000);
    channel->Attribs.Volume.Update();
    channel->Attribs.Pan.Set(0x2000);
    channel->Attribs.Pan.Update();
    stream->Flags |= 1;
    if (!channel->Start(&stream->Sample)) {
        stream->Flags &= ~5u;
        return false;
    }
    if (stream->PauseCount > 0) {
        channel->Pause();
        stream->Flags = (stream->Flags & ~1u) | 2;
    }
    return true;
}

// game.exe 0x00407E60
void Audio_Stream_Stop(AudioStreamClass *stream)
{
    if (stream == 0 || stream->Channel == 0)
        return;
    stream->Channel->Stop();
    stream->Flags &= ~7u;
    stream->Count = stream->ReadPos = stream->WritePos = stream->PieceSize = 0;
}

// game.exe 0x00408060: the time of the stream's last data request or
// stop while it played (the speech AI waits after it).
long long Audio_Stream_Last_Time(AudioStreamClass *stream)
{
    return stream != 0 ? stream->LastTime : 0;
}

// game.exe 0x00407FA0 (strncpy of 0x50 into +0xA4; port: 31 characters)
void Audio_Stream_Set_Name(AudioStreamClass *stream, char const *name)
{
    if (stream == 0 || name == 0)
        return;
    strncpy(stream->Name, name, sizeof(stream->Name) - 1);
    stream->Name[sizeof(stream->Name) - 1] = 0;
}

// game.exe 0x00407F90
bool Audio_Stream_Is_Playing(AudioStreamClass *stream)
{
    return stream != 0 && (stream->Flags & 1) != 0;
}

// game.exe 0x00407FE0: the volume ramps to 0.
void Audio_Stream_Fade_Out(AudioStreamClass *stream)
{
    if (stream != 0 && stream->Channel != 0)
        stream->Channel->Attribs.Volume.Adjust(0);
}

// game.exe 0x00407FF0: playing and its volume still moving.
bool Audio_Stream_Is_Fading(AudioStreamClass *stream)
{
    if (stream == 0 || !(stream->Flags & 1) || stream->Channel == 0)
        return false;
    return stream->Channel->Attribs.Volume.Current != stream->Channel->Attribs.Volume.Target;
}

void Audio_Stream_Set_Volume(AudioStreamClass *stream, int volume)
{
    if (stream != 0 && stream->Channel != 0)
        stream->Channel->Attribs.Volume.Set(volume);
}

// game.exe 0x00407ED0
void Audio_Stream_Pause(AudioStreamClass *stream)
{
    if (stream == 0)
        return;
    if (stream->PauseCount == 0 && stream->Channel != 0) {
        stream->Channel->Pause();
        if (stream->Flags & 1)
            stream->Flags = (stream->Flags & ~1u) | 2;
    }
    stream->PauseCount++;
}

// game.exe 0x00407F20
void Audio_Stream_Resume(AudioStreamClass *stream)
{
    if (stream == 0 || stream->PauseCount == 0)
        return;
    if (--stream->PauseCount == 0 && stream->Channel != 0) {
        if (stream->Flags & 2)
            stream->Flags = (stream->Flags & ~2u) | 1;
        stream->Channel->Resume();
    }
}

// game.exe 0x00408190: every stream pauses (counted, as 0x00407ED0).
void Audio_Streams_Pause_All(void)
{
    for (AudioStreamClass *stream = Streams; stream != 0; stream = stream->Next)
        Audio_Stream_Pause(stream);
}

// game.exe 0x00408210 (as 0x00407F20)
void Audio_Streams_Resume_All(void)
{
    for (AudioStreamClass *stream = Streams; stream != 0; stream = stream->Next)
        Audio_Stream_Resume(stream);
}

// game.exe 0x00408120 (inferred name): every stream is held, so that
// Audio_Streams_Stop_All leaves it alone (Play_Movie).
void Audio_Streams_Hold_All(void)
{
    for (AudioStreamClass *stream = Streams; stream != 0; stream = stream->Next)
        stream->HoldCount++;
}

// game.exe 0x00408150 (inferred name)
void Audio_Streams_Unhold_All(void)
{
    for (AudioStreamClass *stream = Streams; stream != 0; stream = stream->Next)
        if (--stream->HoldCount < 0)
            stream->HoldCount = 0;
}

// game.exe 0x004080C0 (inferred name): the channels of the streams not
// held stop.
void Audio_Streams_Stop_All(void)
{
    for (AudioStreamClass *stream = Streams; stream != 0; stream = stream->Next)
        if (stream->HoldCount == 0 && stream->Channel != 0)
            stream->Channel->Stop();
}

// game.exe 0x004082F0 (inferred name; 0x004082B0 is the same to 0): every
// stream channel's volume ramps to `volume`. The exe's level is at +0x10
// of the stream's channel; the port's channel volume is its Attribs.
void Audio_Streams_Adjust_Volume(int volume)
{
    for (AudioStreamClass *stream = Streams; stream != 0; stream = stream->Next)
        if (stream->Channel != 0)
            stream->Channel->Attribs.Volume.Adjust(volume);
}
