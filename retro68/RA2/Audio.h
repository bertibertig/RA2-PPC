// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// Westwood's audio library inside game.exe 1.006 (0x00401000-0x0040AD00):
// the clock, levels, the device and its 16 channels, the DirectSound
// driver "Direct Sound Driver V2.0" with its mixer, the sample bank
// (audio.idx/audio.bag), the event system the VocClass sounds play
// through, and the WAV streams for music and speech. No assert path names
// the files; the names here are inferred (Audio.cpp, Audiodrv.cpp,
// Audioidx.cpp, Audioevt.cpp, Audiostr.cpp).
//
// Volumes and pans are levels of 0..0x4000 (1.0 = 0x4000, pan centre
// 0x2000), kept as 16.16 fixed point; the pitch level is a percentage
// (100 = the sample's rate).
//
// Port deviation (docs/findings.md, "Sound in the front end"): the exe
// runs its mixer (every 33 ms, time critical) and its stream reader
// (every 1000 ms) as threads under critical sections. Mac OS 9 gives the
// port no preemptive threads; both bodies run as background tasks of the
// message pump and of Sleep (RA2AddBackgroundTask), single-threaded, so
// the critical sections are left out.

#ifndef RA2_AUDIO_H
#define RA2_AUDIO_H

class CCFileClass;
class FileClass;
class MixFileClass;
struct IDirectSound;

// game.exe 0x004084C0 clears it, 0x004084D0 completes it.
struct AudioFormat {
    int Size;            // +0x00 4 once filled in
    int Type;            // +0x04 0 PCM, 1 IMA ADPCM, 2 decoded
    int Rate;            // +0x08 samples per second
    int Channels;        // +0x0C
    int Bytes;           // +0x10 bytes per sample (2 for IMA's output)
    int BytesPerSecond;  // +0x14 of the source data (a quarter for IMA)
    int BlockSize;       // +0x18 IMA block size
    int Reserved;        // +0x1C
};
void Audio_Format_Clear(AudioFormat &format);   // game.exe 0x004084C0
void Audio_Format_Update(AudioFormat &format);  // game.exe 0x004084D0

// game.exe 0x00407030..0x004070F0: a level that follows its target, at
// once or at a rate per millisecond. 0x28 bytes.
class AudioLevelClass
{
public:
    void Init(int value);                 // game.exe 0x00407030
    void Set(int value);                  // game.exe 0x00407080: at once
    void Adjust(int value);               // game.exe 0x004070A0: ramp to it
    void Set_Rate(int range, unsigned ms);  // game.exe 0x004070D0
    bool Update(void);                    // game.exe 0x004070F0
    int Value(void) const { return (int)(Current >> 16); }
    int Target_Value(void) const { return (int)(Target >> 16); }
    bool Changed(void) const { return (Flags & 2) != 0; }
    void Clear_Changed(void) { Flags &= ~2u; }

    unsigned Flags;     // +0x00 1 immediate, 2 changed since the last service
    unsigned Current;   // +0x04 16.16
    unsigned Target;    // +0x08 16.16
    unsigned Rate;      // +0x0C 16.16 per ms
    long long MaxStep;  // +0x10 ms, the longest step
    long long LastTime; // +0x18
};

// game.exe 0x00401000: volume (+0x00), pitch (+0x28), pan (+0x50).
class AudioAttribsClass
{
public:
    void Init(void);                         // game.exe 0x00401000
    void Update(void);                       // game.exe 0x00401080
    bool Changed(void) const;                // game.exe 0x004010A0
    void Clear_Changed(void);                // game.exe 0x00401170
    int Frequency(int rate) const;           // game.exe 0x00401190

    AudioLevelClass Volume;
    AudioLevelClass Pitch;
    AudioLevelClass Pan;
};

// The category levels Audio_Init creates (0x0083144C..0x00831468). The
// master level becomes the device's own once the device is open.
extern AudioAttribsClass *MasterAttribs;  // 0x0083144C
extern AudioAttribsClass *VoiceAttribs;   // 0x00831450 (inferred: Options' voice volume)
extern AudioAttribsClass *ScoreAttribs;   // 0x00831454 (inferred: Options' score volume)
extern AudioAttribsClass *SoundAttribs;   // 0x00831458 (inferred: Options' sound volume)
extern AudioAttribsClass *Attribs5;       // 0x0083145C (category unknown)
extern AudioAttribsClass *Attribs6;       // 0x00831460 (Play_Movie fades it)
extern AudioAttribsClass *Attribs7;       // 0x00831464 (category unknown)
extern AudioAttribsClass *Attribs8;       // 0x00831468 (Play_Movie fades it)

class AudioChannelClass;
class AudioDeviceClass;
struct DSChannelClass;

typedef void (*AudioChannelProc)(AudioChannelClass *channel);

// A sample a channel plays: its format and, for a whole sample in memory,
// its data (audio.bag samples); streams hand the channel their data
// through Get_More_Data instead.
struct AudioSampleClass {
    AudioFormat Format;          // +0x14 in the exe's sample
    unsigned char *Data;
    int Size;
};

// A mixer channel (0x00402040 creates them; 16 per device).
class AudioChannelClass
{
public:
    AudioChannelClass(AudioDeviceClass *device);
    ~AudioChannelClass(void);

    bool Start(AudioSampleClass *sample);  // game.exe 0x00402720 (inferred)
    void Stop(void);                       // game.exe 0x004025B0 (inferred)
    void Pause(void);                      // game.exe 0x00402600 (inferred)
    void Resume(void);                     // game.exe 0x00402650 (inferred)
    bool Is_Playing(void) const { return (Flags & 1) != 0; }
    int Final_Volume(void) const;          // the channel's volume times its category's and the master's

    unsigned Flags;              // +0xA4 bit 0 playing, bit 1 paused
    AudioDeviceClass *Device;    // +0xAC
    void *Owner;                 // +0xC0 the stream or event
    AudioAttribsClass Attribs;   // +0xD8 volume +0xDC, pitch +0x104, pan +0x12C
    AudioAttribsClass *Category; // the category level (port: one pointer)
    int MixedVolume, MixedPan;   // what the driver last applied
    DSChannelClass *Driver;      // +0x158
    AudioChannelProc Data_Done;  // +0x15C the data handed over has been decoded
    AudioChannelProc Get_More_Data;  // +0x160 hand over more (Data, DataSize)
    AudioChannelProc Stopped;    // +0x164 the channel stopped by itself
    AudioSampleClass *Sample;    // +0x168
    unsigned char *Data;         // +0x170
    int DataSize;                // +0x174
    AudioFormat DriverFormat;    // +0x17C the format the driver last set up
    bool FormatChanged;          // +0x19C
    bool Reserved;               // a stream owns it (0x004036C0)
};

// The device (0x1E8 bytes in the exe, 0x00402C70 opens it).
class AudioDeviceClass
{
public:
    AudioDeviceClass(void);
    int Allocate_Channels(int count);           // game.exe 0x00403530
    AudioChannelClass *Reserve_Channel(void);    // game.exe 0x004036C0 (inferred)
    void Release_Channel(AudioChannelClass *);   // (inferred)
    AudioChannelClass *Free_Channel(void);       // a channel for an event (inferred)
    void Pause_All(void);                        // game.exe 0x00403770
    void Resume_All(void);                       // game.exe 0x004037C0
    void Stop_All(void);                         // game.exe 0x00403730

    AudioFormat Format;               // +0x44 the default (22050 Hz 16-bit stereo)
    AudioAttribsClass Master;         // +0x68
    int ChannelCount;                 // +0xF0
    int MaxChannels;                  // +0xF4 100, the driver lowers nothing
    AudioChannelClass *Channels[16];  // the exe keeps a list
};

extern AudioDeviceClass *AudioDevice;  // 0x00831438
extern bool AudioEnabled;              // 0x0083143C

// The DirectSound driver (Audiodrv.cpp).
bool DS_Driver_Open(void);                    // game.exe 0x00409390
void DS_Driver_Close(void);                   // game.exe 0x00409F10
bool DS_Device_Open(AudioDeviceClass *device);  // game.exe 0x00409FB0
void DS_Device_Close(void);                   // game.exe 0x0040A130
bool DS_Channel_Create(AudioChannelClass *channel);   // game.exe 0x0040A180
void DS_Channel_Destroy(AudioChannelClass *channel);  // game.exe 0x0040A1F0
bool DS_Channel_Start(AudioChannelClass *channel);    // game.exe 0x0040A260
void DS_Channel_Stop(AudioChannelClass *channel);     // game.exe 0x0040A530
void DS_Channel_Pause(AudioChannelClass *channel);    // game.exe 0x0040A570
void DS_Channel_Resume(AudioChannelClass *channel);   // game.exe 0x0040A590
bool DS_Channel_Is_Playing(AudioChannelClass *channel);  // game.exe 0x0040A5C0
void DS_Channel_Update(AudioChannelClass *channel);   // game.exe 0x0040A5F0
IDirectSound *Audio_Direct_Sound(void);       // game.exe 0x0040A6C0
void Audio_Set_Primary_Format(int rate, int bits, int channels);  // game.exe 0x0040A6E0
void Audio_Restore_Primary_Format(void);      // game.exe 0x0040A770

// The sample bank (Audioidx.cpp).
class AudioIDXData
{
public:
    AudioIDXData(void) : Entries(0), Count(0), Bag(0), DirectoryMode(false), Cache(0) {}
    static AudioIDXData *Create(char const *name, char const *folder);  // game.exe 0x004011C0
    ~AudioIDXData(void);                                  // game.exe 0x00401580
    int FindSampleIndex(char const *name) const;          // game.exe 0x004015C0
    void GetSampleInformation(int index, AudioFormat &format) const;  // game.exe 0x00401640
    AudioSampleClass *Load_Sample(int index);             // game.exe 0x00401C00 (partial)
    char const *Sample_Name(int index) const;

    struct Entry {
        char Name[16];
        unsigned Offset, Size, Rate, Flags, ChunkSize;
    };
    Entry *Entries;        // +0x00
    int Count;             // +0x04
    CCFileClass *Bag;      // +0x10C
    bool DirectoryMode;    // +0x114 a folder of loose WAVs (never in RA2)
    AudioSampleClass **Cache;
};
extern AudioIDXData *AudioIndex;  // 0x00831434
extern MixFileClass *AudioMix;    // 0x00831444 AUDIO.MIX

// The event system (Audioevt.cpp).
struct AudioEventTypeClass;
struct AudioEventClass;

// game.exe 0x00405BF0..0x00406320 (YRpp's name AudioController): the
// handle the game keeps on an event it may change or end later (a looping
// sound, a sound that follows its object). 0x10 bytes; valid only while
// the event still has the serial it had when it was set. The magic is the
// address 0x00830FAC in the exe.
class AudioController
{
public:
    AudioController(void);                 // game.exe 0x00405BF0
    ~AudioController(void);                // game.exe 0x00405C10
    void Init(void);                       // game.exe 0x00405BF0
    void Destroy(void);                    // game.exe 0x00405C10
    void Stop(void);                       // game.exe 0x00405D50: at once
    void End(void);                        // game.exe 0x00405FE0: with the decay sample
    void End_Looping(void);                // game.exe 0x00406070: End for a sound that loops for ever
    void Set_Event(AudioEventClass *event, AudioEventTypeClass *type);  // game.exe 0x00406100
    AudioEventClass *Get_Event(void);      // game.exe 0x00406140
    AudioEventTypeClass *Get_Event_Type(void) const;  // game.exe 0x00406180

    AudioEventClass *Event;      // +0x00
    int Serial;                  // +0x04
    AudioEventTypeClass *Type;   // +0x08
    void const *Magic;           // +0x0C

private:
    bool Is_Valid_Event(void) const;
    AudioController(AudioController const &);
    AudioController &operator=(AudioController const &);
};
bool Audio_Events_Init(AudioDeviceClass *device, AudioIDXData *index);  // game.exe 0x00403EB0
void Audio_Events_Shutdown(void);                     // game.exe 0x00403F80
AudioEventTypeClass *Audio_Event_Type(char const *name);  // game.exe 0x004063C0
bool Audio_Event_Type_Add_Sample(AudioEventTypeClass *type, char const *name);  // game.exe 0x004064B0
void Audio_Event_Type_Set_Volume(AudioEventTypeClass *type, int volume);  // game.exe 0x00406560
void Audio_Event_Type_Set_Min_Volume(AudioEventTypeClass *type, float volume);  // game.exe 0x00406600
void Audio_Event_Type_Set_Priority(AudioEventTypeClass *type, int priority);  // game.exe 0x00406550
void Audio_Event_Type_Set_Limit(AudioEventTypeClass *type, int limit);  // game.exe 0x004065E0
void Audio_Event_Type_Set_Range(AudioEventTypeClass *type, int range);  // game.exe 0x004065F0
void Audio_Event_Type_Set_Attack(AudioEventTypeClass *type, int count);  // game.exe 0x00406530
void Audio_Event_Type_Set_Decay(AudioEventTypeClass *type, int count);  // game.exe 0x00406540
void Audio_Event_Type_Set_Loop(AudioEventTypeClass *type, int count);  // game.exe 0x00406650
void Audio_Event_Type_Set_Delay(AudioEventTypeClass *type, int low, int high);  // game.exe 0x00406610
void Audio_Event_Type_Set_Frequency_Shift(AudioEventTypeClass *type, int low, int high);  // game.exe 0x00406620
void Audio_Event_Type_Set_Volume_Shift(AudioEventTypeClass *type, int shift);  // game.exe 0x00406630
bool Audio_Event_Type_Is_Looping(AudioEventTypeClass const *type);  // game.exe 0x00406660
int Audio_Event_Type_Range(AudioEventTypeClass const *type);  // game.exe 0x00405110
float Audio_Event_Type_Min_Volume(AudioEventTypeClass const *type);  // game.exe 0x00405120
unsigned Audio_Event_Type_Flags(AudioEventTypeClass const *type);  // game.exe 0x00405140
bool Audio_Event_Type_Valid(AudioEventTypeClass const *type);
char const *Audio_Event_Type_Name(AudioEventTypeClass const *type);  // game.exe 0x00405150
// Port only (perf, Phase 5): reads every sample of the type into the
// sample cache now (AudioIDXData::Load_Sample), not at its first play.
void Audio_Event_Type_Preload(AudioEventTypeClass const *type);
bool Audio_Parse_Priority(char const *token, int *priority);  // game.exe 0x004067E0
bool Audio_Parse_Control(char const *token, unsigned *control);  // game.exe 0x00406830
bool Audio_Parse_Type(char const *token, unsigned *type);  // game.exe 0x00406880
void Audio_Event_Type_Set_Control(AudioEventTypeClass *type, unsigned control);  // game.exe 0x00406580
void Audio_Event_Type_Set_Type(AudioEventTypeClass *type, unsigned flags);  // game.exe 0x004065D0
AudioEventClass *Audio_Event_Create(AudioEventTypeClass *type);  // game.exe 0x00405170
void Audio_Event_Stop(AudioEventClass *event);        // game.exe 0x00405300
void Audio_Event_Skip_Attack(AudioEventClass *event); // game.exe 0x004052F0
void Audio_Event_Pause(AudioEventClass *event);       // game.exe 0x004053F0
void Audio_Event_Resume(AudioEventClass *event);      // game.exe 0x00405440
AudioEventTypeClass *Audio_Event_Get_Type(AudioEventClass const *event);  // game.exe 0x00406320
void Audio_Events_Counts(int *alive, int *peak);      // port debugging aid
void Audio_Event_Set_Volume(AudioEventClass *event, int volume);  // 0x004061E0's store
void Audio_Event_Set_Pan(AudioEventClass *event, int pan);  // 0x00406280's store
void Audio_Events_AI(void);                           // game.exe 0x004041B0
void Audio_Events_Pause(void);                        // game.exe 0x00404FB0
void Audio_Events_Resume(void);                       // game.exe 0x00405020
void Audio_Events_Stop_All(void);                     // game.exe 0x00404E50

// The streams (Audiostr.cpp).
class AudioStreamClass;
bool Audio_Streams_Init(void);                        // game.exe 0x00407480
void Audio_Streams_Shutdown(void);                    // game.exe 0x004076B0
AudioStreamClass *Audio_Stream_Create(AudioDeviceClass *device, unsigned ms, AudioAttribsClass *category);  // game.exe 0x00407790
void Audio_Stream_Destroy(AudioStreamClass *stream);  // game.exe 0x004079C0
bool Audio_Stream_Play_WAV(AudioStreamClass *stream, char const *name, bool from_mix);  // game.exe 0x00407A90
void Audio_Stream_Stop(AudioStreamClass *stream);     // game.exe 0x00407E60
bool Audio_Stream_Is_Playing(AudioStreamClass *stream);  // game.exe 0x00407F90
void Audio_Stream_Fade_Out(AudioStreamClass *stream); // game.exe 0x00407FE0
bool Audio_Stream_Is_Fading(AudioStreamClass *stream);  // game.exe 0x00407FF0
void Audio_Stream_Pause(AudioStreamClass *stream);    // game.exe 0x00407ED0
void Audio_Stream_Resume(AudioStreamClass *stream);   // game.exe 0x00407F20
void Audio_Stream_Set_Volume(AudioStreamClass *stream, int volume);
long long Audio_Stream_Last_Time(AudioStreamClass *stream);  // game.exe 0x00408060
void Audio_Stream_Set_Name(AudioStreamClass *stream, char const *name);  // game.exe 0x00407FA0
void Audio_Streams_Pause_All(void);                   // game.exe 0x00408190
void Audio_Streams_Resume_All(void);                  // game.exe 0x00408210
void Audio_Streams_Hold_All(void);                    // game.exe 0x00408120 (inferred name)
void Audio_Streams_Unhold_All(void);                  // game.exe 0x00408150 (inferred name)
void Audio_Streams_Stop_All(void);                    // game.exe 0x004080C0 (inferred name)
void Audio_Streams_Adjust_Volume(int volume);         // game.exe 0x004082F0 (inferred name)
bool Read_WAV_File(FileClass &file, AudioFormat &format, int *data_size);  // game.exe 0x00408530
long Audio_Format_Bytes_To_Ms(AudioFormat const &format, long bytes);  // game.exe 0x00408480
extern AudioStreamClass *SpeechStream;  // 0x00AD095C (EVA, VoxClass 0x007156D0)
extern AudioStreamClass *TauntStream;   // 0x00AD0968 (0x00715F10)

// The library's entry points (Audio.cpp).
long long Audio_Get_Time(void);         // game.exe 0x004092D0
bool Audio_Init(bool enable);           // game.exe 0x00406AD0
void Audio_Shutdown(void);              // game.exe 0x00406C80
void Audio_Pause(void);                 // game.exe 0x00406DE0
void Audio_Resume(void);                // game.exe 0x00406E00
bool Audio_Is_Available(void);          // game.exe 0x00406F30
bool Audio_Is_Enabled(void);            // game.exe 0x00406F40
// game.exe 0x00406EA0 (inferred name Audio_Service): services the audio
// at most every 0x21 ms: the events (0x004041B0), the VocClass queue
// (0x00714330), the speech AI (0x00715BA0, VoxClass::AI), the theme
// (0x006E7CD0) and 0x007717C0 (unknown, not ported).
void Audio_Service(void);

// Port only (m6.5): the per-sound log lines ("audio: event ... plays",
// "sound at ...") only with RA2_SOUND_LOG=1: on the G3 a log line per
// sound costs frame time in a battle (docs/findings.md "A busy battle on
// the PowerBook").
bool Audio_Log_Enabled(void);

// The Randomizer the audio choices draw from (0x00839218, game.exe
// 0x006388A0 RandomRanged; not the scenario's).
int Audio_Random_Ranged(int low, int high);
// game.exe 0x00638840 on the same Randomizer (Random()); the port's
// stand-in draws from the same generator as Audio_Random_Ranged.
unsigned Audio_Random(void);

#endif
