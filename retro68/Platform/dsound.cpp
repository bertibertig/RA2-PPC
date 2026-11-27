// RA2 PPC, GNU General Public License version 3 (LICENSE).
// RA2 PPC: DirectSound on the Sound Manager (see dsound.h).
//
// A secondary buffer keeps the Windows bytes (16-bit little-endian or
// 8-bit unsigned PCM) for Lock and a big-endian copy that Unlock updates
// for the Sound Manager. Play takes a channel from a pool and queues the
// buffer from its current position; a callBackCmd at the end either
// queues it again (DSBPLAY_LOOPING) or marks the buffer stopped. The
// primary buffer's volume attenuates every channel. Duplicated buffers
// share the sample data, as in DirectSound.

#include <math.h>
#include <stdlib.h>
#include <string.h>

#ifdef macintosh
#include <Sound.h>
#endif

#include "dsound.h"
#include "ra2_platform.h"

#define MAX_CHANNELS 16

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
#endif

#ifdef macintosh
static double Attenuation(LONG hundredthsOfDb)
{
    if (hundredthsOfDb <= DSBVOLUME_MIN)
        return 0.0;
    return pow(10.0, (double)hundredthsOfDb / 2000.0);
}
#endif

class SoundBuffer : public IDirectSoundBuffer
{
public:
    SoundBuffer(SampleData *data, const WAVEFORMATEX &format, DWORD flags)
        : m_nRefs(1), m_pData(data), m_Format(format), m_nFlags(flags), m_nVolume(0), m_nPan(0),
          m_nFrequency(format.nSamplesPerSec), m_nPosition(0), m_bPlaying(false), m_bLooping(false),
          m_nStartTick(0), m_nGeneration(0)
#ifdef macintosh
          , m_pChannel(NULL)
#endif
    {
        data->refs++;
    }
    virtual ~SoundBuffer()
    {
        Stop();
        if (--m_pData->refs == 0) {
            free(m_pData->windows);
            free(m_pData->native);
            delete m_pData;
        }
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
        if (write)
            *write = position;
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
        Service();
        *status = (m_bPlaying ? DSBSTATUS_PLAYING : 0) | (m_bPlaying && m_bLooping ? DSBSTATUS_LOOPING : 0);
        return DS_OK;
    }
    HRESULT Initialize(void *, LPDSBUFFERDESC) { return DSERR_ALLOCATED; }
    HRESULT Lock(DWORD offset, DWORD bytes, LPVOID *audio1, LPDWORD bytes1, LPVOID *audio2, LPDWORD bytes2,
                 DWORD flags)
    {
        DWORD size = m_pData->bytes;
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
        m_nPosition = position < m_pData->bytes ? position : 0;
        return DS_OK;
    }
    HRESULT SetFormat(const WAVEFORMATEX *) { return DSERR_INVALIDCALL; }
    HRESULT SetVolume(LONG volume)
    {
        if (volume < DSBVOLUME_MIN || volume > DSBVOLUME_MAX)
            return DSERR_INVALIDPARAM;
        m_nVolume = volume;
        ApplyVolume();
        return DS_OK;
    }
    HRESULT SetPan(LONG pan)
    {
        if (pan < DSBPAN_LEFT || pan > DSBPAN_RIGHT)
            return DSERR_INVALIDPARAM;
        m_nPan = pan;
        ApplyVolume();
        return DS_OK;
    }
    HRESULT SetFrequency(DWORD frequency)
    {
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

    DWORD BytesPerSecond() const
    {
        DWORD rate = m_nFrequency * m_Format.nBlockAlign;
        return rate ? rate : 1;
    }
    DWORD CurrentPosition()
    {
        if (!m_bPlaying)
            return m_nPosition;
        DWORD bytes = (DWORD)((unsigned long long)(GetTickCount() - m_nStartTick) * BytesPerSecond() / 1000);
        bytes += m_nPosition;
        if (m_bLooping)
            return bytes % m_pData->bytes;
        return bytes < m_pData->bytes ? bytes : m_pData->bytes;
    }
    void Convert(unsigned char *from, DWORD bytes)
    {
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
    }
    void ApplyVolume();
    // Ends a play that has run out (the host build has no callback).
    void Service()
    {
#ifndef macintosh
        if (m_bPlaying && !m_bLooping &&
            GetTickCount() - m_nStartTick >=
                (DWORD)((unsigned long long)(m_pData->bytes - m_nPosition) * 1000 / BytesPerSecond())) {
            m_bPlaying = false;
            m_nPosition = 0;
        }
#endif
    }
#ifdef macintosh
    void Queue();
    static pascal void Callback(SndChannelPtr channel, SndCommand *command);
#endif

    ULONG m_nRefs;
    SampleData *m_pData;
    WAVEFORMATEX m_Format;
    DWORD m_nFlags;
    LONG m_nVolume, m_nPan;
    DWORD m_nFrequency;
    DWORD m_nPosition;
    volatile bool m_bPlaying;
    bool m_bLooping;
    DWORD m_nStartTick;
    volatile short m_nGeneration;
#ifdef macintosh
    Channel *m_pChannel;
    ExtSoundHeader m_Header;
#endif
};

#ifdef macintosh

#define DSOUND_CALLBACK_TAG 0x44534E44L // 'DSND'

static void Immediate(SndChannelPtr channel, short cmd, short param1, long param2)
{
    SndCommand command;
    command.cmd = cmd;
    command.param1 = param1;
    command.param2 = param2;
    SndDoImmediate(channel, &command);
}

// Queues the buffer from m_nPosition with a callback at its end. Also
// called at interrupt time for looping buffers.
void SoundBuffer::Queue()
{
    SndCommand command;
    DWORD position = m_nPosition - m_nPosition % m_Format.nBlockAlign;
    memset(&m_Header, 0, sizeof(m_Header));
    m_Header.samplePtr = (Ptr)(m_pData->native + position);
    m_Header.numChannels = m_Format.nChannels;
    m_Header.sampleRate = (UnsignedFixed)((unsigned long)m_nFrequency << 16);
    m_Header.encode = extSH;
    m_Header.baseFrequency = kMiddleC;
    m_Header.numFrames = (long)((m_pData->bytes - position) / m_Format.nBlockAlign);
    m_Header.sampleSize = (short)m_Format.wBitsPerSample;
    command.cmd = bufferCmd;
    command.param1 = 0;
    command.param2 = (long)&m_Header;
    SndDoCommand(m_pChannel->channel, &command, true);
    command.cmd = callBackCmd;
    command.param1 = m_nGeneration;
    command.param2 = DSOUND_CALLBACK_TAG;
    SndDoCommand(m_pChannel->channel, &command, true);
}

// Interrupt time: the queued sound has been played.
pascal void SoundBuffer::Callback(SndChannelPtr channel, SndCommand *command)
{
    Channel *slot = (Channel *)channel->userInfo;
    SoundBuffer *buffer = slot ? slot->owner : NULL;
    if (command->param2 != DSOUND_CALLBACK_TAG || buffer == NULL || command->param1 != buffer->m_nGeneration)
        return;
    if (buffer->m_bLooping && buffer->m_bPlaying) {
        buffer->m_nPosition = 0;
        buffer->Queue();
        return;
    }
    buffer->m_bPlaying = false;
    buffer->m_nPosition = 0;
    slot->owner = NULL;
    buffer->m_pChannel = NULL;
}

static Channel *TakeChannel(SoundBuffer *owner)
{
    for (int i = 0; i < MAX_CHANNELS; i++) {
        Channel *slot = &s_aChannels[i];
        if (slot->owner != NULL)
            continue;
        if (slot->channel == NULL) {
            if (s_pCallbackUPP == NULL)
                s_pCallbackUPP = NewSndCallBackUPP(SoundBuffer::Callback);
            if (SndNewChannel(&slot->channel, sampledSynth, initStereo, s_pCallbackUPP) != noErr) {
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

#endif

// The shell's shutdown: the channels must not outlive the application
// (their callbacks point into its code).
extern "C" void RA2DSoundShutdown(void)
{
#ifdef macintosh
    for (int i = 0; i < MAX_CHANNELS; i++) {
        Channel *slot = &s_aChannels[i];
        if (slot->channel != NULL)
            SndDisposeChannel(slot->channel, true);
        slot->channel = NULL;
        slot->owner = NULL;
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
    m_bLooping = (flags & DSBPLAY_LOOPING) != 0;
    Service();
    if (m_bPlaying) {
        RA2Log("dsound: Play while still playing");
        return DS_OK;
    }
#ifdef macintosh
    m_pChannel = TakeChannel(this);
    if (m_pChannel == NULL)
        return DS_OK;
    m_nGeneration++;
    ApplyVolume();
    m_bPlaying = true;
    m_nStartTick = GetTickCount();
    Queue();
#else
    m_bPlaying = true;
    m_nStartTick = GetTickCount();
#endif
    return DS_OK;
}

HRESULT SoundBuffer::Stop()
{
    if (!m_bPlaying)
        return DS_OK;
    m_nPosition = CurrentPosition();
    m_bPlaying = false;
#ifdef macintosh
    Channel *slot = m_pChannel;
    m_nGeneration++;
    if (slot != NULL) {
        Immediate(slot->channel, flushCmd, 0, 0);
        Immediate(slot->channel, quietCmd, 0, 0);
        slot->owner = NULL;
    }
    m_pChannel = NULL;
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
    RA2Log("dsound: created (%d channels)", MAX_CHANNELS);
    return DS_OK;
}
