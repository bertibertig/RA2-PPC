// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// Westwood's audio library in game.exe 1.006 (see Audio.h): the clock,
// the levels, the device and its channels, and the entry points the game
// calls (Audio_Init, Audio_Service, ...). File name inferred.

#include "Audio.h"

#include <stdlib.h>
#include <string.h>

#include <windows.h>

#include "Mixfile.h"
#if RA2_YURI
#include "Ccfile.h"
#endif
#include "Theme.h"
#include "Vocclass.h"
#include "Vox.h"
#include "ra2_platform.h"

#include "Pk.h"

extern PKey FastKey;

// ---------------------------------------------------------------------
// The clock.

namespace {

long long (*AudioClock)(void) = 0;  // 0x00831558
unsigned AudioClockLast = 0;        // 0x0079A750 (inferred) the last timeGetTime
unsigned AudioClockWraps = 0;       // 0x0079A754 (inferred)

// game.exe 0x00409310: timeGetTime with its wraps counted, 64 bits.
long long Clock_WinMM(void)
{
    unsigned now = timeGetTime();
    if (now < AudioClockLast)
        AudioClockWraps++;
    AudioClockLast = now;
    return ((long long)AudioClockWraps << 32) | now;
}

// game.exe 0x00409280: the performance counter in ms (0x004092E0) when
// QueryPerformanceFrequency works, else the WinMM clock. The port has no
// performance counter, so it takes the exe's fallback.
void Audio_Clock_Init(void)
{
    AudioClock = Clock_WinMM;
}

} // namespace

// game.exe 0x004092D0 (inferred name)
long long Audio_Get_Time(void)
{
    if (AudioClock == 0)
        Audio_Clock_Init();
    return AudioClock();
}

// ---------------------------------------------------------------------
// Formats and levels.

// game.exe 0x004084C0
void Audio_Format_Clear(AudioFormat &format)
{
    memset(&format, 0, sizeof(format));
}

// game.exe 0x004084D0
void Audio_Format_Update(AudioFormat &format)
{
    format.BytesPerSecond = format.Bytes * format.Channels * format.Rate;
    if (format.Type == 1 || format.Type == 2)
        format.BytesPerSecond >>= 2;
}

// game.exe 0x00407030
void AudioLevelClass::Init(int value)
{
    Flags = 0;
    LastTime = Audio_Get_Time();
    Flags |= 1;
    MaxStep = 1000;
    Target = (unsigned)value << 16;
    Rate = 0x10624D;  // 0x4000 in 1000 ms
    Update();
}

// game.exe 0x00407080
void AudioLevelClass::Set(int value)
{
    Flags |= 1;
    Target = (unsigned)value << 16;
}

// game.exe 0x004070A0
void AudioLevelClass::Adjust(int value)
{
    Flags &= ~1u;
    if (Target == Current)
        LastTime = Audio_Get_Time();
    Target = (unsigned)value << 16;
}

// game.exe 0x004070D0
void AudioLevelClass::Set_Rate(int range, unsigned ms)
{
    Rate = ((unsigned)range << 16) / ms;
    MaxStep = ms;
}

// game.exe 0x004070F0: toward the target, at once or by the time since
// the last update (at most MaxStep ms) times the rate.
bool AudioLevelClass::Update(void)
{
    if (Target == Current)
        return false;
    if (Flags & 1) {
        Current = Target;
        Flags |= 2;
        return true;
    }
    long long now = Audio_Get_Time();
    long long elapsed = now - LastTime;
    LastTime = now;
    if (elapsed > MaxStep)
        elapsed = MaxStep;
    unsigned step = (unsigned)elapsed * Rate;
    if (Target < Current) {
        unsigned left = Current - Target;
        Current -= step < left ? step : left;
    } else {
        unsigned left = Target - Current;
        Current += step < left ? step : left;
    }
    Flags |= 2;
    return true;
}

// game.exe 0x00401000: volume full, pitch 100 %, pan centre; volume and
// pan move 0x4000 per second, the pitch 10 % per second.
void AudioAttribsClass::Init(void)
{
    Volume.Init(0x4000);
    Pitch.Init(100);
    Pan.Init(0x2000);
    Pitch.Set_Rate(10, 1000);
    Volume.Set_Rate(0x4000, 1000);
    Pan.Set_Rate(0x4000, 1000);
}

// game.exe 0x00401080
void AudioAttribsClass::Update(void)
{
    Volume.Update();
    Pitch.Update();
    Pan.Update();
}

// game.exe 0x004010A0
bool AudioAttribsClass::Changed(void) const
{
    return Volume.Changed() || Pitch.Changed() || Pan.Changed();
}

// game.exe 0x00401170
void AudioAttribsClass::Clear_Changed(void)
{
    Volume.Clear_Changed();
    Pan.Clear_Changed();
    Pitch.Clear_Changed();
}

// game.exe 0x00401190
int AudioAttribsClass::Frequency(int rate) const
{
    return Pitch.Value() * rate / 100;
}

namespace {
// The eight category levels (0x00830FD8, 0x008311F8, 0x00831290, ...).
AudioAttribsClass CategoryLevels[8];
}

AudioAttribsClass *MasterAttribs = 0;  // 0x0083144C
AudioAttribsClass *VoiceAttribs = 0;   // 0x00831450
AudioAttribsClass *ScoreAttribs = 0;   // 0x00831454
AudioAttribsClass *SoundAttribs = 0;   // 0x00831458
AudioAttribsClass *Attribs5 = 0;       // 0x0083145C
AudioAttribsClass *Attribs6 = 0;       // 0x00831460
AudioAttribsClass *Attribs7 = 0;       // 0x00831464
AudioAttribsClass *Attribs8 = 0;       // 0x00831468

// ---------------------------------------------------------------------
// The device and its channels.

AudioDeviceClass *AudioDevice = 0;  // 0x00831438
bool AudioEnabled = false;          // 0x0083143C
AudioIDXData *AudioIndex = 0;       // 0x00831434
MixFileClass *AudioMix = 0;         // 0x00831444

// game.exe 0x00402040 (inferred: a channel, its attributes and its
// driver data, 0x0040A180).
AudioChannelClass::AudioChannelClass(AudioDeviceClass *device)
    : Flags(0), Device(device), Owner(0), Category(0), MixedVolume(-1), MixedPan(-1), Driver(0),
      Data_Done(0), Get_More_Data(0), Stopped(0), Sample(0), Data(0), DataSize(0), FormatChanged(false),
      Reserved(false)
{
    Attribs.Init();
    Audio_Format_Clear(DriverFormat);
    DS_Channel_Create(this);
}

AudioChannelClass::~AudioChannelClass(void)
{
    Stop();
    DS_Channel_Destroy(this);
}

// game.exe 0x00402720 (inferred name): start `sample` (its data in memory,
// or none for a stream, which hands its data over through Get_More_Data).
bool AudioChannelClass::Start(AudioSampleClass *sample)
{
    Stop();
    Sample = sample;
    Data = sample->Data;
    DataSize = sample->Data != 0 ? sample->Size : 0;
    Flags |= 1;
    Flags &= ~2u;
    MixedVolume = MixedPan = -1;
    if (!DS_Channel_Start(this)) {
        Flags &= ~1u;
        return false;
    }
    return true;
}

// game.exe 0x004025B0 (inferred name)
void AudioChannelClass::Stop(void)
{
    if (!(Flags & 1))
        return;
    DS_Channel_Stop(this);
    Flags &= ~3u;
    Data = 0;
    DataSize = 0;
}

// game.exe 0x00402600 (inferred name)
void AudioChannelClass::Pause(void)
{
    if ((Flags & 3) == 1) {
        DS_Channel_Pause(this);
        Flags |= 2;
    }
}

// game.exe 0x00402650 (inferred name)
void AudioChannelClass::Resume(void)
{
    if ((Flags & 3) == 3) {
        Flags &= ~2u;
        DS_Channel_Resume(this);
    }
}

// The level the driver applies (the exe's device service 0x00402FFA
// combines the channel's, its category's and the master's; the product
// is inferred).
int AudioChannelClass::Final_Volume(void) const
{
    long long volume = Attribs.Volume.Value();
    if (Category != 0)
        volume = volume * Category->Volume.Value() >> 14;
    if (MasterAttribs != 0)
        volume = volume * MasterAttribs->Volume.Value() >> 14;
    return (int)volume;
}

AudioDeviceClass::AudioDeviceClass(void) : ChannelCount(0), MaxChannels(100)
{
    Audio_Format_Clear(Format);
    Master.Init();
    memset(Channels, 0, sizeof(Channels));
}

// game.exe 0x00403530: up to `count` channels; returns how many.
int AudioDeviceClass::Allocate_Channels(int count)
{
    int made = 0;
    while (ChannelCount < MaxChannels && ChannelCount < 16) {
        AudioChannelClass *channel = new AudioChannelClass(this);
        if (channel == 0 || channel->Driver == 0) {
            delete channel;
            break;
        }
        Channels[ChannelCount++] = channel;
        made++;
        if (--count == 0)
            break;
    }
    return made;
}

// game.exe 0x004036C0 (inferred): a channel a stream keeps for itself.
AudioChannelClass *AudioDeviceClass::Reserve_Channel(void)
{
    for (int i = ChannelCount - 1; i >= 0; i--) {
        if (!Channels[i]->Reserved && !Channels[i]->Is_Playing()) {
            Channels[i]->Reserved = true;
            return Channels[i];
        }
    }
    return 0;
}

void AudioDeviceClass::Release_Channel(AudioChannelClass *channel)
{
    if (channel != 0) {
        channel->Stop();
        channel->Reserved = false;
        channel->Owner = 0;
        channel->Data_Done = channel->Get_More_Data = channel->Stopped = 0;
    }
}

// A channel that is not a stream's and not playing (inferred: the exe's
// event manager takes channels by priority, Audioevt.cpp).
AudioChannelClass *AudioDeviceClass::Free_Channel(void)
{
    for (int i = 0; i < ChannelCount; i++)
        if (!Channels[i]->Reserved && !Channels[i]->Is_Playing())
            return Channels[i];
    return 0;
}

// game.exe 0x00403730
void AudioDeviceClass::Stop_All(void)
{
    for (int i = 0; i < ChannelCount; i++)
        Channels[i]->Stop();
}

// game.exe 0x00403770
void AudioDeviceClass::Pause_All(void)
{
    for (int i = 0; i < ChannelCount; i++)
        Channels[i]->Pause();
}

// game.exe 0x004037C0
void AudioDeviceClass::Resume_All(void)
{
    for (int i = 0; i < ChannelCount; i++)
        Channels[i]->Resume();
}

// ---------------------------------------------------------------------
// The entry points.

// game.exe 0x00406AD0 (the exe logs nothing here). `enable` comes from
// 0x007F4CC8 (1, "-noaudio" clears it). Any failure leaves the game
// without audio (0x0083143C = 0), but the streams and the event system
// exist either way.
bool Audio_Init(bool enable)
{
    Audio_Clock_Init();
    for (int i = 0; i < 8; i++)
        CategoryLevels[i].Init();
    MasterAttribs = &CategoryLevels[0];
    ScoreAttribs = &CategoryLevels[1];
    VoiceAttribs = &CategoryLevels[2];
    SoundAttribs = &CategoryLevels[3];
    Attribs5 = &CategoryLevels[4];
    Attribs7 = &CategoryLevels[5];
    Attribs6 = &CategoryLevels[6];
    Attribs8 = &CategoryLevels[7];
    if (enable) {
        enable = false;
        // 0x00402940, 0x00402AF0: the audio system and its one driver.
        if (DS_Driver_Open()) {
            AudioDeviceClass *device = new AudioDeviceClass;
            device->Format.Size = 4;
            device->Format.Type = 0;
            device->Format.Rate = 22050;
            device->Format.Channels = 2;
            device->Format.Bytes = 2;
            Audio_Format_Update(device->Format);
            // 0x00402C70(-1, &format): the device on the driver.
            if (DS_Device_Open(device)) {
                AudioDevice = device;
                if (device->Allocate_Channels(16) == 16) {
                    MasterAttribs = &device->Master;
#if RA2_YURI
                    // gamemd.exe 0x00406C43: AUDIOMD.MIX (in LANGMD.MIX)
                    // when it is there, else AUDIO.MIX.
                    {
                        CCFileClass md("AUDIOMD.MIX");
                        AudioMix = new MixFileClass(md.Is_Available() ? "AUDIOMD.MIX" : "AUDIO.MIX", &FastKey);
                    }
#else
                    AudioMix = new MixFileClass("AUDIO.MIX", &FastKey);
#endif
                    AudioIndex = AudioIDXData::Create("audio", 0);
                    enable = AudioIndex != 0;
                }
            } else {
                delete device;
            }
        }
    }
    Audio_Streams_Init();
    if (!Audio_Events_Init(AudioDevice, AudioIndex))
        enable = false;
    // 0x007156D0 (VoxClass, the "EVA Stream") and 0x00715F10: the speech
    // (EVA) and taunt streams.
    VoxClass::Init_Speech();
    TauntStream = Audio_Stream_Create(AudioDevice, 3000, VoiceAttribs);
    AudioEnabled = enable;
    RA2Log("Audio_Init: %s (%d channels, %d samples)", enable ? "audio on" : "no audio",
           AudioDevice != 0 ? AudioDevice->ChannelCount : 0, AudioIndex != 0 ? AudioIndex->Count : 0);
    return true;
}

// game.exe 0x00406C80
void Audio_Shutdown(void)
{
    if (AudioDevice != 0)
        AudioDevice->Stop_All();
    Audio_Events_Stop_All();
    VoxClass::Shutdown_Speech();  // 0x00715780
    Audio_Stream_Destroy(TauntStream);
    TauntStream = 0;
    Audio_Events_Shutdown();
    Audio_Streams_Shutdown();
    delete AudioIndex;
    AudioIndex = 0;
    delete AudioMix;
    AudioMix = 0;
    if (AudioDevice != 0) {
        for (int i = 0; i < AudioDevice->ChannelCount; i++)
            delete AudioDevice->Channels[i];
        AudioDevice->ChannelCount = 0;
        DS_Device_Close();
        delete AudioDevice;
        AudioDevice = 0;
    }
    DS_Driver_Close();
    AudioEnabled = false;
}

// game.exe 0x00406DE0: the channels, the events and the VocClass sounds
// pause (Play_Movie).
void Audio_Pause(void)
{
    if (AudioDevice != 0)
        AudioDevice->Pause_All();
    Audio_Events_Pause();
    VocClass::Pause_All();
}

// game.exe 0x00406E00
void Audio_Resume(void)
{
    VocClass::Resume_All();
    Audio_Events_Resume();
    if (AudioDevice != 0)
        AudioDevice->Resume_All();
}

// game.exe 0x00406F30
bool Audio_Is_Available(void)
{
    return AudioDevice != 0;
}

// game.exe 0x00406F40 (inferred: whether audio is on, 0x0083143C)
bool Audio_Is_Enabled(void)
{
    return AudioEnabled;
}

// game.exe 0x00406EA0
void Audio_Service(void)
{
    static bool busy = false;          // 0x0083146C
    static long long last = 0;         // 0x00831470
    if (busy || AudioDevice == 0)
        return;
    busy = true;
    long long now = Audio_Get_Time();
    if (now - last > 0x21) {
        Audio_Events_AI();
        VocClass::Service();
        VoxClass::AI();  // 0x00715BA0
        // 0x007717C0: not ported.
        Theme.AI();
        last = now;
    }
    busy = false;
}

// game.exe 0x006388A0 on the Randomizer 0x00839218 (Westwood's R250
// generator, seeded by 0x00638790). Stand-in until the Randomizer is
// ported: the C library's generator in the same range. The front end's
// sounds have one sample each, so nothing audible depends on it yet.
int Audio_Random_Ranged(int low, int high)
{
    if (low > high) {
        int swap = low;
        low = high;
        high = swap;
    }
    if (low == high)
        return low;
    return low + RA2Rand() % (high - low + 1);
}

// Port only (m6.5, see Audio.h).
bool Audio_Log_Enabled(void)
{
    // Looked up each time (at most 16 entries, only when a sound starts):
    // an autotest's "env RA2_SOUND_LOG 1" may come after the first sound.
    char const *value = RA2GetEnv("RA2_SOUND_LOG");
    return value != 0 && value[0] == '1';
}
