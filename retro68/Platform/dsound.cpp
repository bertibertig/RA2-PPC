// RA2 PPC, GNU General Public License version 3 (LICENSE).
// RA2 PPC: DirectSound on the Sound Manager (see dsound.h).
//
// A secondary buffer keeps the Windows bytes (16-bit little-endian or
// 8-bit unsigned PCM) for Lock and a big-endian copy that Unlock updates
// for the Sound Manager. Duplicated buffers share the sample data, as in
// DirectSound. The primary buffer's volume attenuates every channel.
//
// Playing takes a Sound Manager channel from a pool. A buffer played once
// is queued from its position to its end with a callBackCmd after it. A
// looping buffer is a ring the game refills behind the play cursor (the
// game's mixer, RA2/Audiodrv.cpp, and the Bink shim): it is queued as
// RING_SEGMENTS segments, each its own bufferCmd followed by a callBackCmd;
// the callback (interrupt time) counts the segment as played and queues
// it again behind the others, so the ring plays without a gap and the
// play cursor is the start of the segment the Sound Manager is playing
// (its real position, to a segment). The game's mixer uses frames of a
// quarter of its buffer, the segments match them.
//
// The host build plays silently: a software mixer advances every playing
// buffer in real time (so the play cursor and the end of a sound follow
// the clock), and with RA2_HOST_AUDIO_DUMP=file.wav it writes the mix,
// 22050 Hz 16-bit stereo, to that file for checking.

#include <math.h>
#include <stdlib.h>
#include <string.h>

#ifdef macintosh
#include <Memory.h>
#include <Sound.h>
#else
#include <stdio.h>
#endif

#include "dsound.h"
#include "ra2_platform.h"

#ifdef macintosh
#include <Gestalt.h>

// Virtual memory (on by default on the PowerBook): the Sound Manager
// calls SoundBuffer::Callback at interrupt time, and a page fault there,
// while the File Manager is busy (the game streams music and movies),
// hangs the whole machine. Everything interrupt time touches is held in
// physical memory: the application's code and globals (the callback and
// what it calls: QueueSegment, memset, libgcc) once, each buffer object
// (its sound headers) and each sample buffer while they exist.
extern "C" char _text[], _etext[], _data[], _end[];

static bool s_bHold;

static void Hold(void *address, unsigned long bytes)
{
    if (s_bHold && address != NULL && bytes != 0)
        HoldMemory(address, bytes);
}

static void Unhold(void *address, unsigned long bytes)
{
    if (s_bHold && address != NULL && bytes != 0)
        UnholdMemory(address, bytes);
}

static void Hold_Application(void)
{
    static bool s_bDone;
    if (s_bDone)
        return;
    s_bDone = true;
    long vm = 0;
    s_bHold = Gestalt(gestaltVMAttr, &vm) == noErr && (vm & (1L << gestaltVMPresent)) != 0;
    if (!s_bHold)
        return;
    OSErr code = HoldMemory(_text, (unsigned long)(_etext - _text));
    OSErr data = HoldMemory(_data, (unsigned long)(_end - _data));
    RA2Log("dsound: virtual memory on; code %lu KB (%d) and data %lu KB (%d) held",
           (unsigned long)(_etext - _text) / 1024, (int)code, (unsigned long)(_end - _data) / 1024, (int)data);
}
#else
#define Hold(address, bytes) ((void)0)
#define Unhold(address, bytes) ((void)0)
#endif

// The game's 16 mixer channels and its stream channels share 16 buffers;
// Bink brings one more.
#define MAX_CHANNELS 24
#define RING_SEGMENTS 4

struct SampleData {
    unsigned refs;
    DWORD bytes;
    unsigned char *windows; // as the game wrote it
    unsigned char *native;  // big-endian copy for the Sound Manager
};

static LONG s_nMasterVolume; // primary buffer, hundredths of a dB

class SoundBuffer;

#ifdef macintosh
struct Channel {
    SndChannelPtr channel;
    SoundBuffer *volatile owner;
};
static Channel s_aChannels[MAX_CHANNELS];
static SndCallBackUPP s_pCallbackUPP;
#else
#define HOST_RATE 22050
#define MAX_HOST_BUFFERS 64
static SoundBuffer *s_apHostBuffers[MAX_HOST_BUFFERS];
static void HostAdvance(void);
#endif

static double Attenuation(LONG hundredthsOfDb)
{
    if (hundredthsOfDb <= DSBVOLUME_MIN)
        return 0.0;
    return pow(10.0, (double)hundredthsOfDb / 2000.0);
}

class SoundBuffer : public IDirectSoundBuffer
{
public:
    SoundBuffer(SampleData *data, const WAVEFORMATEX &format, DWORD flags)
        : m_nRefs(1), m_pData(data), m_Format(format), m_nFlags(flags), m_nVolume(0), m_nPan(0),
          m_nFrequency(format.nSamplesPerSec), m_nPosition(0), m_bPlaying(false), m_bLooping(false),
          m_nStartTick(0), m_nGeneration(0), m_nSegmentBytes(0), m_nFirstSegment(0), m_nSegmentsPlayed(0)
#ifdef macintosh
          , m_pChannel(NULL)
#else
          , m_nFraction(0)
#endif
    {
        data->refs++;
        Hold(this, sizeof(*this));
        // A ring the game refills by quarters: segments of whole frames.
        DWORD align = format.nBlockAlign ? format.nBlockAlign : 1;
        if (!(flags & DSBCAPS_PRIMARYBUFFER) && data->bytes >= RING_SEGMENTS * align &&
            data->bytes % (RING_SEGMENTS * align) == 0)
            m_nSegmentBytes = data->bytes / RING_SEGMENTS;
#ifndef macintosh
        for (int i = 0; i < MAX_HOST_BUFFERS; i++)
            if (s_apHostBuffers[i] == NULL) {
                s_apHostBuffers[i] = this;
                break;
            }
#endif
    }
    virtual ~SoundBuffer()
    {
        Stop();
#ifndef macintosh
        for (int i = 0; i < MAX_HOST_BUFFERS; i++)
            if (s_apHostBuffers[i] == this)
                s_apHostBuffers[i] = NULL;
#endif
        if (--m_pData->refs == 0) {
            free(m_pData->windows);
            Unhold(m_pData->native, m_pData->bytes);
            free(m_pData->native);
            Unhold(m_pData, sizeof(*m_pData));
            delete m_pData;
        }
        Unhold(this, sizeof(*this));
    }

    HRESULT QueryInterface(REFIID, void **object) { *object = NULL; return E_NOINTERFACE; }
    ULONG AddRef() { return ++m_nRefs; }
    ULONG Release()
    {
        ULONG refs = --m_nRefs;
        if (refs == 0)
            delete this;
        return refs;
    }
    HRESULT GetCaps(LPDSBCAPS caps)
    {
        caps->dwFlags = m_nFlags;
        caps->dwBufferBytes = m_pData->bytes;
        caps->dwUnlockTransferRate = 0;
        caps->dwPlayCpuOverhead = 0;
        return DS_OK;
    }
    HRESULT GetCurrentPosition(LPDWORD play, LPDWORD write)
    {
        DWORD position = CurrentPosition();
        if (play)
            *play = position;
        if (write) {
            // DirectSound's write cursor is a little ahead of the play
            // cursor; here the start of the next segment.
            DWORD next = position;
            if (m_bPlaying && m_bLooping && m_nSegmentBytes)
                next = (position / m_nSegmentBytes + 1) % RING_SEGMENTS * m_nSegmentBytes;
            *write = next;
        }
        return DS_OK;
    }
    HRESULT GetFormat(WAVEFORMATEX *format, DWORD size, LPDWORD written)
    {
        if (format) {
            if (size > sizeof(m_Format))
                size = sizeof(m_Format);
            memcpy(format, &m_Format, size);
        }
        if (written)
            *written = sizeof(m_Format);
        return DS_OK;
    }
    HRESULT GetVolume(LPLONG volume) { *volume = m_nVolume; return DS_OK; }
    HRESULT GetPan(LPLONG pan) { *pan = m_nPan; return DS_OK; }
    HRESULT GetFrequency(LPDWORD frequency) { *frequency = m_nFrequency; return DS_OK; }
    HRESULT GetStatus(LPDWORD status)
    {
#ifndef macintosh
        HostAdvance();
#endif
        *status = (m_bPlaying ? DSBSTATUS_PLAYING : 0) | (m_bPlaying && m_bLooping ? DSBSTATUS_LOOPING : 0);
        return DS_OK;
    }
    HRESULT Initialize(void *, LPDSBUFFERDESC) { return DSERR_ALLOCATED; }
    HRESULT Lock(DWORD offset, DWORD bytes, LPVOID *audio1, LPDWORD bytes1, LPVOID *audio2, LPDWORD bytes2,
                 DWORD flags)
    {
        DWORD size = m_pData->bytes;
#ifndef macintosh
        HostAdvance(); // what was played is mixed before it is overwritten
#endif
        if (flags & DSBLOCK_FROMWRITECURSOR)
            offset = CurrentPosition();
        if (flags & DSBLOCK_ENTIREBUFFER) {
            offset = 0;
            bytes = size;
        }
        if (offset >= size || bytes > size)
            return DSERR_INVALIDPARAM;
        *audio1 = m_pData->windows + offset;
        *bytes1 = offset + bytes <= size ? bytes : size - offset;
        if (audio2)
            *audio2 = offset + bytes > size ? m_pData->windows : NULL;
        if (bytes2)
            *bytes2 = offset + bytes > size ? offset + bytes - size : 0;
        return DS_OK;
    }
    HRESULT Play(DWORD, DWORD, DWORD flags);
    HRESULT SetCurrentPosition(DWORD position)
    {
#ifndef macintosh
        HostAdvance();
#endif
        if (m_bPlaying)
            return DS_OK; // the port moves the cursor of a stopped buffer only
        m_nPosition = position < m_pData->bytes ? position - position % BlockAlign() : 0;
        return DS_OK;
    }
    HRESULT SetFormat(const WAVEFORMATEX *) { return DSERR_INVALIDCALL; }
    HRESULT SetVolume(LONG volume)
    {
        if (volume < DSBVOLUME_MIN || volume > DSBVOLUME_MAX)
            return DSERR_INVALIDPARAM;
#ifndef macintosh
        HostAdvance();
#endif
        m_nVolume = volume;
        ApplyVolume();
        return DS_OK;
    }
    HRESULT SetPan(LONG pan)
    {
        if (pan < DSBPAN_LEFT || pan > DSBPAN_RIGHT)
            return DSERR_INVALIDPARAM;
#ifndef macintosh
        HostAdvance();
#endif
        m_nPan = pan;
        ApplyVolume();
        return DS_OK;
    }
    // On the Mac the rate applies from the next queued segment.
    HRESULT SetFrequency(DWORD frequency)
    {
#ifndef macintosh
        HostAdvance();
#endif
        m_nFrequency = frequency ? frequency : m_Format.nSamplesPerSec;
        return DS_OK;
    }
    HRESULT Stop();
    HRESULT Unlock(LPVOID audio1, DWORD bytes1, LPVOID audio2, DWORD bytes2)
    {
        Convert((unsigned char *)audio1, bytes1);
        if (audio2)
            Convert((unsigned char *)audio2, bytes2);
        return DS_OK;
    }
    HRESULT Restore() { return DS_OK; }

    DWORD BlockAlign() const { return m_Format.nBlockAlign ? m_Format.nBlockAlign : 1; }
    DWORD BytesPerSecond() const
    {
        DWORD rate = m_nFrequency * m_Format.nBlockAlign;
        return rate ? rate : 1;
    }
    DWORD CurrentPosition()
    {
#ifdef macintosh
        if (!m_bPlaying)
            return m_nPosition;
        if (m_bLooping && m_nSegmentBytes) {
            unsigned long played = m_nSegmentsPlayed;
            if (played == 0)
                return m_nPosition; // still in the first, possibly partial, segment
            return (DWORD)((m_nFirstSegment + played) % RING_SEGMENTS) * m_nSegmentBytes;
        }
        DWORD bytes = (DWORD)((unsigned long long)(GetTickCount() - m_nStartTick) * BytesPerSecond() / 1000);
        bytes += m_nPosition;
        bytes -= bytes % BlockAlign();
        if (m_bLooping)
            return bytes % m_pData->bytes;
        return bytes < m_pData->bytes ? bytes : m_pData->bytes;
#else
        HostAdvance();
        return m_nPosition;
#endif
    }
    // The big-endian copy of the range the game wrote (Unlock).
    void Convert(unsigned char *from, DWORD bytes)
    {
#ifdef macintosh
        DWORD offset = (DWORD)(from - m_pData->windows);
        if (offset >= m_pData->bytes)
            return;
        if (offset + bytes > m_pData->bytes)
            bytes = m_pData->bytes - offset;
        unsigned char *to = m_pData->native + offset;
        if (m_Format.wBitsPerSample == 16) {
            for (DWORD i = 0; i + 1 < bytes; i += 2) {
                to[i] = from[i + 1];
                to[i + 1] = from[i];
            }
        } else {
            memcpy(to, from, bytes);
        }
#else
        (void)from;
        (void)bytes; // the host mixer reads the Windows bytes
#endif
    }
    void ApplyVolume();
#ifdef macintosh
    void QueueOnce();
    void ReleaseChannel();
    void QueueSegment(unsigned segment, DWORD from);
    static pascal void Callback(SndChannelPtr channel, SndCommand *command);
#else
    void HostMix(long *mix, unsigned frames);
#endif

    ULONG m_nRefs;
    SampleData *m_pData;
    WAVEFORMATEX m_Format;
    DWORD m_nFlags;
    LONG m_nVolume, m_nPan;
    DWORD m_nFrequency;
    DWORD m_nPosition; // stopped: the cursor; Mac playing: where the play began
    volatile bool m_bPlaying;
    bool m_bLooping;
    DWORD m_nStartTick;
    volatile short m_nGeneration;
    DWORD m_nSegmentBytes;    // 0: not a ring
    unsigned m_nFirstSegment; // the segment the play began in
    volatile unsigned long m_nSegmentsPlayed;
#ifdef macintosh
    Channel *m_pChannel;
    ExtSoundHeader m_aHeader[RING_SEGMENTS];
#else
    unsigned long m_nFraction; // 16.16 frames between two output frames
#endif
};

#ifdef macintosh

#define DSOUND_CALLBACK_TAG 0x44534E00L // 'DSN' and the segment number

static void Immediate(SndChannelPtr channel, short cmd, short param1, long param2)
{
    SndCommand command;
    command.cmd = cmd;
    command.param1 = param1;
    command.param2 = param2;
    SndDoImmediate(channel, &command);
}

static void FillHeader(ExtSoundHeader &header, const SoundBuffer &buffer, DWORD from, DWORD to)
{
    memset(&header, 0, sizeof(header));
    header.samplePtr = (Ptr)(buffer.m_pData->native + from);
    header.numChannels = buffer.m_Format.nChannels;
    header.sampleRate = (UnsignedFixed)((unsigned long)buffer.m_nFrequency << 16);
    header.encode = extSH;
    header.baseFrequency = kMiddleC;
    header.numFrames = (long)((to - from) / buffer.BlockAlign());
    header.sampleSize = (short)buffer.m_Format.wBitsPerSample;
}

// A buffer played once: from m_nPosition to its end.
void SoundBuffer::QueueOnce()
{
    SndCommand command;
    FillHeader(m_aHeader[0], *this, m_nPosition, m_pData->bytes);
    command.cmd = bufferCmd;
    command.param1 = 0;
    command.param2 = (long)&m_aHeader[0];
    SndDoCommand(m_pChannel->channel, &command, true);
    command.cmd = callBackCmd;
    command.param1 = m_nGeneration;
    command.param2 = DSOUND_CALLBACK_TAG | 0xFF;
    SndDoCommand(m_pChannel->channel, &command, true);
}

// One segment of a ring from `from` to its end, then its callback. Also
// called at interrupt time (SndDoCommand with noWait may be).
void SoundBuffer::QueueSegment(unsigned segment, DWORD from)
{
    SndCommand command;
    FillHeader(m_aHeader[segment], *this, from, (segment + 1) * m_nSegmentBytes);
    if (m_aHeader[segment].numFrames > 0) { // a cursor on the segment's end leaves nothing
        command.cmd = bufferCmd;
        command.param1 = 0;
        command.param2 = (long)&m_aHeader[segment];
        SndDoCommand(m_pChannel->channel, &command, true);
    }
    command.cmd = callBackCmd;
    command.param1 = m_nGeneration;
    command.param2 = DSOUND_CALLBACK_TAG | (long)segment;
    SndDoCommand(m_pChannel->channel, &command, true);
}

// Interrupt time: a queued part has been played.
pascal void SoundBuffer::Callback(SndChannelPtr channel, SndCommand *command)
{
    Channel *slot = (Channel *)channel->userInfo;
    SoundBuffer *buffer = slot ? slot->owner : NULL;
    if ((command->param2 & ~0xFFL) != DSOUND_CALLBACK_TAG || buffer == NULL ||
        command->param1 != buffer->m_nGeneration || !buffer->m_bPlaying)
        return;
    unsigned segment = (unsigned)(command->param2 & 0xFF);
    if (segment < RING_SEGMENTS && buffer->m_bLooping) {
        buffer->m_nSegmentsPlayed++;
        buffer->QueueSegment(segment, segment * buffer->m_nSegmentBytes);
        return;
    }
    if (segment == 0xFF && buffer->m_bLooping) {
        buffer->m_nPosition = 0;
        buffer->m_nStartTick = GetTickCount();
        buffer->QueueOnce();
        return;
    }
    // Finished. The channel stays with the buffer: it is handed back at
    // task level (ReleaseChannel), with a flush, so that nothing the
    // Sound Manager still holds can point into a buffer that is reused
    // or deleted.
    buffer->m_bPlaying = false;
    buffer->m_nPosition = 0;
}

// Task level: the channel quiet and free again.
void SoundBuffer::ReleaseChannel()
{
    Channel *slot = m_pChannel;
    if (slot == NULL)
        return;
    m_nGeneration++;
    Immediate(slot->channel, flushCmd, 0, 0);
    Immediate(slot->channel, quietCmd, 0, 0);
    m_pChannel = NULL;
    slot->owner = NULL;
}

static Channel *TakeChannel(SoundBuffer *owner)
{
    for (int i = 0; i < MAX_CHANNELS; i++) {
        Channel *slot = &s_aChannels[i];
        if (slot->owner != NULL && !slot->owner->m_bPlaying)
            slot->owner->ReleaseChannel(); // finished at interrupt time
        if (slot->owner != NULL)
            continue;
        if (slot->channel == NULL) {
            if (s_pCallbackUPP == NULL)
                s_pCallbackUPP = NewSndCallBackUPP(SoundBuffer::Callback);
            // The channel record (with its command queue) is ours, so it
            // can be held: the Sound Manager reads it at interrupt time.
            SndChannelPtr record = (SndChannelPtr)NewPtrClear(sizeof(SndChannel));
            if (record == NULL) {
                RA2Log("dsound: no memory for a channel");
                return NULL;
            }
            record->qLength = stdQLength;
            Hold(record, sizeof(SndChannel));
            slot->channel = record;
            if (SndNewChannel(&slot->channel, sampledSynth, initStereo, s_pCallbackUPP) != noErr) {
                Unhold(record, sizeof(SndChannel));
                DisposePtr((Ptr)record);
                slot->channel = NULL;
                RA2Log("dsound: SndNewChannel failed");
                return NULL;
            }
            slot->channel->userInfo = (long)slot;
        }
        slot->owner = owner;
        return slot;
    }
    RA2Log("dsound: all %d channels busy", MAX_CHANNELS);
    return NULL;
}

#else // the host's silent mixer

static FILE *s_pDump;
static bool s_bDumpChecked;
static DWORD s_nMixStart;
static unsigned long long s_nMixed; // output frames since s_nMixStart
static unsigned long s_nDumpFrames;
static unsigned long s_nDumpPatched;
static bool s_bMixing;

static void PutLE32(unsigned char *p, unsigned long v)
{
    p[0] = (unsigned char)v;
    p[1] = (unsigned char)(v >> 8);
    p[2] = (unsigned char)(v >> 16);
    p[3] = (unsigned char)(v >> 24);
}

static void WriteDumpHeader(void)
{
    unsigned char header[44];
    unsigned long data = s_nDumpFrames * 4;
    memcpy(header, "RIFF", 4);
    PutLE32(header + 4, 36 + data);
    memcpy(header + 8, "WAVEfmt ", 8);
    PutLE32(header + 16, 16);
    header[20] = 1; header[21] = 0;            // PCM
    header[22] = 2; header[23] = 0;            // stereo
    PutLE32(header + 24, HOST_RATE);
    PutLE32(header + 28, HOST_RATE * 4);
    header[32] = 4; header[33] = 0;            // block align
    header[34] = 16; header[35] = 0;           // bits
    memcpy(header + 36, "data", 4);
    PutLE32(header + 40, data);
    long here = ftell(s_pDump);
    fseek(s_pDump, 0, SEEK_SET);
    fwrite(header, 1, sizeof(header), s_pDump);
    fseek(s_pDump, here < 44 ? 44 : here, SEEK_SET);
    fflush(s_pDump);
    s_nDumpPatched = s_nDumpFrames;
}

// One buffer's part of `frames` output frames, at its frequency, volume
// and pan (DirectSound's: the louder side stays at the buffer volume).
void SoundBuffer::HostMix(long *mix, unsigned frames)
{
    const unsigned char *data = m_pData->windows;
    DWORD align = BlockAlign();
    DWORD count = m_pData->bytes / align;
    DWORD frame = m_nPosition / align;
    unsigned long step = (unsigned long)(((unsigned long long)m_nFrequency << 16) / HOST_RATE);
    double level = Attenuation(m_nVolume) * Attenuation(s_nMasterVolume);
    long left = (long)(level * (m_nPan > 0 ? Attenuation(-m_nPan) : 1.0) * 4096.0 + 0.5);
    long right = (long)(level * (m_nPan < 0 ? Attenuation(m_nPan) : 1.0) * 4096.0 + 0.5);
    bool stereo = m_Format.nChannels == 2;
    bool sixteen = m_Format.wBitsPerSample == 16;

    if (count == 0)
        return;
    for (unsigned i = 0; i < frames; i++) {
        const unsigned char *p = data + frame * align;
        long l, r;
        if (sixteen) {
            l = (short)(p[0] | (p[1] << 8));
            r = stereo ? (short)(p[2] | (p[3] << 8)) : l;
        } else {
            l = ((long)p[0] - 128) << 8;
            r = stereo ? ((long)p[1] - 128) << 8 : l;
        }
        mix[2 * i] += l * left >> 12;
        mix[2 * i + 1] += r * right >> 12;
        m_nFraction += step;
        frame += m_nFraction >> 16;
        m_nFraction &= 0xFFFF;
        if (frame >= count) {
            if (!m_bLooping) {
                m_bPlaying = false;
                m_nPosition = 0;
                m_nFraction = 0;
                return;
            }
            frame %= count;
        }
    }
    m_nPosition = frame * align;
}

// Mixes every playing buffer up to now (in real time; with nothing
// playing the dump gets silence).
static void HostAdvance(void)
{
    if (s_bMixing)
        return;
    if (!s_bDumpChecked) {
        s_bDumpChecked = true;
        const char *path = getenv("RA2_HOST_AUDIO_DUMP");
        if (path != NULL && *path != '\0') {
            s_pDump = fopen(path, "wb");
            if (s_pDump != NULL) {
                WriteDumpHeader();
                RA2Log("dsound: host mix written to %s (22050 Hz 16-bit stereo)", path);
            } else {
                RA2Log("dsound: cannot write %s", path);
            }
        }
    }
    s_bMixing = true;
    unsigned long long target = (unsigned long long)(GetTickCount() - s_nMixStart) * HOST_RATE / 1000;
    static long mix[2 * 1024];
    static unsigned char out[4 * 1024];
    while (s_nMixed < target) {
        unsigned frames = target - s_nMixed > 1024 ? 1024 : (unsigned)(target - s_nMixed);
        memset(mix, 0, sizeof(mix[0]) * 2 * frames);
        for (int b = 0; b < MAX_HOST_BUFFERS; b++) {
            SoundBuffer *buffer = s_apHostBuffers[b];
            if (buffer != NULL && buffer->m_bPlaying && !(buffer->m_nFlags & DSBCAPS_PRIMARYBUFFER))
                buffer->HostMix(mix, frames);
        }
        if (s_pDump != NULL) {
            for (unsigned i = 0; i < 2 * frames; i++) {
                long v = mix[i];
                if (v > 32767)
                    v = 32767;
                if (v < -32768)
                    v = -32768;
                out[2 * i] = (unsigned char)v;
                out[2 * i + 1] = (unsigned char)(v >> 8);
            }
            fwrite(out, 4, frames, s_pDump);
            s_nDumpFrames += frames;
        }
        s_nMixed += frames;
    }
    if (s_pDump != NULL && s_nDumpFrames - s_nDumpPatched >= HOST_RATE)
        WriteDumpHeader();
    s_bMixing = false;
}

#endif

// Debug aid (the m3.3 hardware freeze): every 2 s the playing rings, their
// segments played and the Sound Manager's view of the channel, free memory.
extern "C" void RA2DSoundHeartbeat(void)
{
    static DWORD s_nLast;
    DWORD now = GetTickCount();
    if (now - s_nLast < 2000)
        return;
    s_nLast = now;
#ifdef macintosh
    int playing = 0;
    for (int i = 0; i < MAX_CHANNELS; i++) {
        Channel *slot = &s_aChannels[i];
        SoundBuffer *buffer = slot->owner;
        if (buffer == NULL || slot->channel == NULL)
            continue;
        playing++;
        if (!buffer->m_bLooping || !buffer->m_nSegmentBytes)
            continue;
        SCStatus status;
        memset(&status, 0, sizeof(status));
        SndChannelStatus(slot->channel, sizeof(status), &status);
        RA2Log("dsound: heartbeat ch %d ring %lu segs %lu busy %d", i, (unsigned long)buffer->m_pData->bytes,
               (unsigned long)buffer->m_nSegmentsPlayed, (int)status.scChannelBusy);
    }
    RA2Log("dsound: heartbeat %d playing, free %ld KB, max block %ld KB", playing, (long)(FreeMem() / 1024),
           (long)(MaxBlock() / 1024));
#endif
}

// The shell's shutdown: the channels must not outlive the application
// (their callbacks point into its code); the host closes its dump.
extern "C" void RA2DSoundShutdown(void)
{
#ifdef macintosh
    for (int i = 0; i < MAX_CHANNELS; i++) {
        Channel *slot = &s_aChannels[i];
        if (slot->channel != NULL) {
            SndDisposeChannel(slot->channel, true);
            Unhold(slot->channel, sizeof(SndChannel));
            DisposePtr((Ptr)slot->channel);
        }
        slot->channel = NULL;
        slot->owner = NULL;
    }
#else
    if (s_pDump != NULL) {
        HostAdvance();
        WriteDumpHeader();
        fclose(s_pDump);
        s_pDump = NULL;
        RA2Log("dsound: host mix closed, %lu frames", s_nDumpFrames);
    }
#endif
}

void SoundBuffer::ApplyVolume()
{
#ifdef macintosh
    if (m_pChannel == NULL)
        return;
    double level = Attenuation(m_nVolume) * Attenuation(s_nMasterVolume);
    double left = level * (m_nPan > 0 ? Attenuation(-m_nPan) : 1.0);
    double right = level * (m_nPan < 0 ? Attenuation(m_nPan) : 1.0);
    long l = (long)(left * 256.0 + 0.5), r = (long)(right * 256.0 + 0.5);
    Immediate(m_pChannel->channel, volumeCmd, 0, (r << 16) | l);
#endif
}

HRESULT SoundBuffer::Play(DWORD, DWORD, DWORD flags)
{
    if (m_nFlags & DSBCAPS_PRIMARYBUFFER)
        return DS_OK;
#ifndef macintosh
    HostAdvance();
#endif
    if (m_bPlaying) {
        m_bLooping = (flags & DSBPLAY_LOOPING) != 0;
        return DS_OK;
    }
    m_bLooping = (flags & DSBPLAY_LOOPING) != 0;
    m_nSegmentsPlayed = 0;
    m_nFirstSegment = m_nSegmentBytes ? m_nPosition / m_nSegmentBytes : 0;
    m_nStartTick = GetTickCount();
#ifdef macintosh
    ReleaseChannel(); // still held from a play that ended
    m_pChannel = TakeChannel(this);
    if (m_pChannel == NULL)
        return DS_OK;
    m_nGeneration++;
    ApplyVolume();
    m_bPlaying = true;
    if (m_bLooping && m_nSegmentBytes) {
        // The ring from the cursor: its segment, then the others in turn.
        for (unsigned i = 0; i < RING_SEGMENTS; i++) {
            unsigned segment = (m_nFirstSegment + i) % RING_SEGMENTS;
            QueueSegment(segment, i == 0 ? m_nPosition : segment * m_nSegmentBytes);
        }
    } else {
        QueueOnce();
    }
#else
    m_nFraction = 0;
    m_bPlaying = true;
#endif
    return DS_OK;
}

HRESULT SoundBuffer::Stop()
{
    if (!m_bPlaying) {
#ifdef macintosh
        ReleaseChannel();
#endif
        return DS_OK;
    }
#ifndef macintosh
    HostAdvance();
#endif
    m_nPosition = CurrentPosition();
    m_bPlaying = false;
#ifdef macintosh
    // Evidence that the Sound Manager plays: a ring advances only through
    // its callbacks.
    if (m_bLooping && m_nSegmentBytes)
        RA2Log("dsound: ring of %lu bytes stopped after %lu segments", (unsigned long)m_pData->bytes,
               (unsigned long)m_nSegmentsPlayed);
    ReleaseChannel();
#endif
    return DS_OK;
}

// The primary buffer: format and volume only.
class PrimaryBuffer : public SoundBuffer
{
public:
    PrimaryBuffer(SampleData *data, const WAVEFORMATEX &format) : SoundBuffer(data, format, DSBCAPS_PRIMARYBUFFER) {}
    HRESULT SetFormat(const WAVEFORMATEX *format)
    {
        m_Format = *format;
        RA2Log("dsound: primary format %u Hz %u bit %u ch", (unsigned)format->nSamplesPerSec,
               (unsigned)format->wBitsPerSample, (unsigned)format->nChannels);
        return DS_OK;
    }
    HRESULT SetVolume(LONG volume)
    {
        if (volume < DSBVOLUME_MIN || volume > DSBVOLUME_MAX)
            return DSERR_INVALIDPARAM;
        m_nVolume = s_nMasterVolume = volume;
        return DS_OK;
    }
    HRESULT GetVolume(LPLONG volume) { *volume = s_nMasterVolume; return DS_OK; }
    HRESULT Lock(DWORD, DWORD, LPVOID *, LPDWORD, LPVOID *, LPDWORD, DWORD) { return DSERR_INVALIDCALL; }
    HRESULT Play(DWORD, DWORD, DWORD) { m_bPlaying = true; return DS_OK; }
    HRESULT Stop() { m_bPlaying = false; return DS_OK; }
};

class DirectSound : public IDirectSound
{
public:
    DirectSound() : m_nRefs(1) {}
    virtual ~DirectSound() {}
    HRESULT QueryInterface(REFIID, void **object) { *object = NULL; return E_NOINTERFACE; }
    ULONG AddRef() { return ++m_nRefs; }
    ULONG Release()
    {
        ULONG refs = --m_nRefs;
        if (refs == 0)
            delete this;
        return refs;
    }
    HRESULT CreateSoundBuffer(LPDSBUFFERDESC desc, IDirectSoundBuffer **buffer, IUnknown *)
    {
        *buffer = NULL;
        if (desc == NULL)
            return DSERR_INVALIDPARAM;
        SampleData *data = new SampleData;
        memset(data, 0, sizeof(*data));
        if (desc->dwFlags & DSBCAPS_PRIMARYBUFFER) {
            WAVEFORMATEX format = {WAVE_FORMAT_PCM, 2, 22050, 88200, 4, 16, 0};
            *buffer = new PrimaryBuffer(data, format);
            return DS_OK;
        }
        const WAVEFORMATEX *format = desc->lpwfxFormat;
        if (format == NULL || format->wFormatTag != WAVE_FORMAT_PCM || desc->dwBufferBytes == 0 ||
            (format->wBitsPerSample != 8 && format->wBitsPerSample != 16) || format->nChannels < 1 ||
            format->nChannels > 2) {
            delete data;
            return DSERR_INVALIDPARAM;
        }
        data->bytes = desc->dwBufferBytes;
        data->windows = (unsigned char *)calloc(1, data->bytes);
        data->native = (unsigned char *)calloc(1, data->bytes);
        if (data->windows == NULL || data->native == NULL) {
            free(data->windows);
            free(data->native);
            delete data;
            return DSERR_OUTOFMEMORY;
        }
        Hold(data->native, data->bytes);
        Hold(data, sizeof(*data));
        if (format->wBitsPerSample == 8) {
            memset(data->windows, 0x80, data->bytes);
            memset(data->native, 0x80, data->bytes);
        }
        RA2Log("dsound: buffer %lu bytes, %u Hz %u bit %u ch", (unsigned long)data->bytes,
                (unsigned)format->nSamplesPerSec, (unsigned)format->wBitsPerSample, (unsigned)format->nChannels);
        WAVEFORMATEX copy = *format;
        copy.nBlockAlign = (WORD)(copy.nChannels * copy.wBitsPerSample / 8);
        *buffer = new SoundBuffer(data, copy, desc->dwFlags);
        return DS_OK;
    }
    HRESULT GetCaps(LPDSCAPS caps)
    {
        DWORD size = caps->dwSize;
        memset(caps, 0, size);
        caps->dwSize = size;
        return DS_OK;
    }
    HRESULT DuplicateSoundBuffer(IDirectSoundBuffer *original, IDirectSoundBuffer **duplicate)
    {
        SoundBuffer *from = static_cast<SoundBuffer *>(original);
        if (from == NULL || (from->m_nFlags & DSBCAPS_PRIMARYBUFFER))
            return DSERR_INVALIDCALL;
        SoundBuffer *copy = new SoundBuffer(from->m_pData, from->m_Format, from->m_nFlags);
        copy->m_nVolume = from->m_nVolume;
        copy->m_nPan = from->m_nPan;
        copy->m_nFrequency = from->m_nFrequency;
        *duplicate = copy;
        return DS_OK;
    }
    HRESULT SetCooperativeLevel(HWND, DWORD) { return DS_OK; }
    HRESULT Compact() { return DS_OK; }
    HRESULT GetSpeakerConfig(LPDWORD config) { *config = 4; return DS_OK; }
    HRESULT SetSpeakerConfig(DWORD) { return DS_OK; }
    HRESULT Initialize(GUID *) { return DSERR_ALLOCATED; }

    ULONG m_nRefs;
};

extern "C" HRESULT WINAPI DirectSoundCreate(GUID *guid, IDirectSound **directSound, IUnknown *outer)
{
    (void)guid;
    (void)outer;
    *directSound = new DirectSound;
#ifndef macintosh
    if (s_nMixStart == 0) {
        s_nMixStart = GetTickCount();
        HostAdvance();
    }
#endif
#ifdef macintosh
    Hold_Application();
#endif
    RA2Log("dsound: created (%d channels)", MAX_CHANNELS);
    return DS_OK;
}
