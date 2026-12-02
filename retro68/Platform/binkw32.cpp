// RA2 PPC, GNU General Public License version 3 (LICENSE).
// RA2 PPC: BINKW32.DLL on the port's Bink decoder (see binkw32.h).
//
// The SDK's model: BinkOpen reads the header (FrameNum = 1); BinkDoFrame
// decodes frame FrameNum and queues its audio; BinkCopyToBuffer converts
// the decoded YUV 4:2:0 picture into a 16-bit surface; BinkNextFrame moves
// to the next frame (after the last one back to 1); BinkWait says whether
// it is still too early for the next frame. The clock is GetTickCount; the
// audio is a looping DirectSound buffer that the decoded samples are
// written into ahead of the play position.

#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "binkw32.h"
#include "ddraw.h"
#include "dsound.h"
#include "ra2_platform.h"
#include "ra2_prof.h"

#include "bink_api.h"

#define AUDIO_RING_SECONDS 2

namespace {

struct Movie {
    BINK bink; // first: the game reads these fields through HBINK
    BinkFile *file;
    HANDLE handle;
    bool ownsHandle;
    DWORD base;     // file position of the .BIK in the handle
    DWORD position; // current position relative to base
    int decoded;    // frame number (1-based) of the decoded picture, 0 = none
    bool paused;
    bool timing;    // startTick is set
    DWORD startTick, pauseTick;
    LONG volume;

    // statistics for the log at BinkClose
    DWORD openTick;
    unsigned long decodes, decodeMs, copies, copyMs;

    // audio
    IDirectSoundBuffer *sound;
    unsigned channels, rate;
    DWORD ringBytes;
    unsigned long written; // samples per channel written since the start
    bool soundPlaying;
    DWORD soundTick;       // when sample 0 played

    // m6.5: audio/picture sync against the sound device's own play cursor
    // (GetCurrentPosition, unwrapped), not the clock: where the audio of
    // the decoded frame starts, and per shown frame how far that sample is
    // from being played (positive = the sound comes later than the picture).
    unsigned long frameAudioAt;
    bool frameHasAudio;
    DWORD lastCursor;
    unsigned long long cursorBytes;
    unsigned long syncCount, syncLate;
    long syncSum, syncMin, syncMax;
    long windowMin, windowMax;  // over the frames since the last log line
    unsigned long windowCount;
};

const char *s_pError = "";
IDirectSound *s_pDirectSound;

// YUV (BT.601, limited range) to 16-bit RGB: 16.16 fixed point terms and
// clamp tables that give the shifted channel bits.
const int kClampOffset = 384;
bool s_bTables;
int s_aY[256], s_aRV[256], s_aGU[256], s_aGV[256], s_aBU[256];
unsigned short s_aR565[1024], s_aG565[1024], s_aB565[1024];
unsigned short s_aR555[1024], s_aG555[1024], s_aB555[1024];

void BuildTables()
{
    for (int i = 0; i < 256; i++) {
        s_aY[i] = (int)floor((i - 16) * 1.164 * 65536.0 + 0.5);
        s_aRV[i] = (int)floor((i - 128) * 1.596 * 65536.0 + 0.5);
        s_aGU[i] = (int)floor((i - 128) * -0.391 * 65536.0 + 0.5);
        s_aGV[i] = (int)floor((i - 128) * -0.813 * 65536.0 + 0.5);
        s_aBU[i] = (int)floor((i - 128) * 2.018 * 65536.0 + 0.5);
    }
    for (int i = 0; i < 1024; i++) {
        int v = i - kClampOffset;
        unsigned c = v < 0 ? 0 : v > 255 ? 255 : (unsigned)v;
        s_aR565[i] = (unsigned short)((c >> 3) << 11);
        s_aG565[i] = (unsigned short)((c >> 2) << 5);
        s_aB565[i] = (unsigned short)(c >> 3);
        s_aR555[i] = (unsigned short)((c >> 3) << 10);
        s_aG555[i] = (unsigned short)((c >> 3) << 5);
        s_aB555[i] = (unsigned short)(c >> 3);
    }
    s_bTables = true;
}

int ReadMovie(void *user, void *buffer, unsigned long count)
{
    Movie *movie = (Movie *)user;
    DWORD got = 0;
    if (!ReadFile(movie->handle, buffer, (DWORD)count, &got, NULL) || got != count)
        return -1;
    movie->position += got;
    return 0;
}

int SeekMovie(void *user, unsigned long offset)
{
    Movie *movie = (Movie *)user;
    if (offset == movie->position)
        return 0;
    if (SetFilePointer(movie->handle, (LONG)(movie->base + offset), NULL, FILE_BEGIN) == 0xFFFFFFFFUL)
        return -1;
    movie->position = (DWORD)offset;
    return 0;
}

DWORD Now()
{
    return GetTickCount();
}

// Milliseconds from frame 1 to frame `frame` (1-based).
DWORD FrameTime(const Movie *movie, DWORD frame)
{
    return (DWORD)((unsigned long long)(frame - 1) * 1000u * movie->bink.FrameRateDiv / movie->bink.FrameRate);
}

LONG DirectSoundVolume(LONG volume)
{
    if (volume <= 0)
        return DSBVOLUME_MIN;
    if (volume >= 32768)
        return 0;
    double db = 2000.0 * log10(volume / 32768.0);
    return db < DSBVOLUME_MIN ? DSBVOLUME_MIN : (LONG)db;
}

void OpenSound(Movie *movie)
{
    movie->channels = BinkFile_AudioChannels(movie->file);
    movie->rate = BinkFile_AudioRate(movie->file);
    if (s_pDirectSound == NULL || movie->channels == 0)
        return;
    WAVEFORMATEX format;
    memset(&format, 0, sizeof(format));
    format.wFormatTag = WAVE_FORMAT_PCM;
    format.nChannels = (WORD)movie->channels;
    format.nSamplesPerSec = movie->rate;
    format.wBitsPerSample = 16;
    format.nBlockAlign = (WORD)(2 * movie->channels);
    format.nAvgBytesPerSec = movie->rate * format.nBlockAlign;
    DSBUFFERDESC desc;
    memset(&desc, 0, sizeof(desc));
    desc.dwSize = sizeof(desc);
    desc.dwFlags = DSBCAPS_CTRLVOLUME | DSBCAPS_GETCURRENTPOSITION2;
    desc.dwBufferBytes = format.nAvgBytesPerSec * AUDIO_RING_SECONDS;
    desc.lpwfxFormat = &format;
    if (s_pDirectSound->CreateSoundBuffer(&desc, &movie->sound, NULL) != DS_OK) {
        RA2Log("bink: no sound buffer");
        movie->sound = NULL;
        return;
    }
    movie->ringBytes = desc.dwBufferBytes;
    void *p1, *p2;
    DWORD b1, b2;
    if (movie->sound->Lock(0, movie->ringBytes, &p1, &b1, &p2, &b2, DSBLOCK_ENTIREBUFFER) == DS_OK) {
        memset(p1, 0, b1);
        movie->sound->Unlock(p1, b1, p2, b2);
    }
    movie->sound->SetVolume(DirectSoundVolume(movie->volume));
}

// Samples per channel played so far (by the clock, as the platform's
// DirectSound reports positions).
unsigned long PlayedSamples(const Movie *movie)
{
    if (!movie->soundPlaying)
        return 0;
    DWORD now = movie->paused ? movie->pauseTick : Now();
    return (unsigned long)((unsigned long long)(now - movie->soundTick) * movie->rate / 1000u);
}

// Writes `count` interleaved samples per channel at sample position `at`
// of the ring (little-endian bytes, as DirectSound buffers hold them), or
// silence when samples is NULL.
void WriteRing(Movie *movie, unsigned long at, const short *samples, unsigned long count)
{
    DWORD align = 2 * movie->channels;
    DWORD offset = (DWORD)((at * align) % movie->ringBytes);
    DWORD bytes = (DWORD)(count * align);
    if (bytes > movie->ringBytes)
        bytes = movie->ringBytes;
    void *p[2];
    DWORD n[2];
    if (movie->sound->Lock(offset, bytes, &p[0], &n[0], &p[1], &n[1], 0) != DS_OK)
        return;
    const short *from = samples;
    for (int part = 0; part < 2; part++) {
        unsigned char *to = (unsigned char *)p[part];
        if (to == NULL)
            continue;
        if (from == NULL) {
            memset(to, 0, n[part]);
            continue;
        }
        for (DWORD i = 0; i < n[part] / 2; i++) {
            unsigned short v = (unsigned short)*from++;
            to[2 * i] = (unsigned char)v;
            to[2 * i + 1] = (unsigned char)(v >> 8);
        }
    }
    movie->sound->Unlock(p[0], n[0], p[1], n[1]);
}

void QueueAudio(Movie *movie)
{
    unsigned count;
    const short *samples = BinkFile_Audio(movie->file, &count);
    if (movie->sound == NULL || count == 0)
        return;
    unsigned long ring = movie->ringBytes / (2 * movie->channels);
    unsigned long played = PlayedSamples(movie);
    if (movie->soundPlaying && movie->written < played + movie->rate / 30) {
        // the decoder fell behind the sound: continue a little ahead of it
        movie->written = played + movie->rate / 30;
    }
    if (movie->written + count > played + ring - movie->rate / 10) {
        unsigned long room = played + ring - movie->rate / 10;
        count = room > movie->written ? (unsigned)(room - movie->written) : 0;
    }
    if (count == 0)
        return;
    movie->frameAudioAt = movie->written;
    movie->frameHasAudio = true;
    WriteRing(movie, movie->written, samples, count);
    movie->written += count;
    // silence after the written part, in case the next frame is late
    unsigned long quiet = movie->rate / 4;
    if (movie->written + quiet <= played + ring)
        WriteRing(movie, movie->written, NULL, quiet);
    if (!movie->soundPlaying && !movie->paused) {
        movie->sound->Play(0, 0, DSBPLAY_LOOPING);
        movie->soundPlaying = true;
        movie->soundTick = Now();
    }
}

// m6.5: samples per channel the device has really played (its play
// cursor, unwrapped; called at least once per frame, the ring holds two
// seconds).
unsigned long DevicePlayedSamples(Movie *movie)
{
    if (movie->sound == NULL || !movie->soundPlaying)
        return 0;
    DWORD play = 0;
    if (movie->sound->GetCurrentPosition(&play, NULL) != DS_OK)
        return (unsigned long)(movie->cursorBytes / (2 * movie->channels));
    DWORD delta = (play + movie->ringBytes - movie->lastCursor) % movie->ringBytes;
    movie->cursorBytes += delta;
    movie->lastCursor = play;
    return (unsigned long)(movie->cursorBytes / (2 * movie->channels));
}

// m6.5: one shown frame's sync sample.
void Measure_Sync(Movie *movie)
{
    if (!movie->frameHasAudio || !movie->soundPlaying || movie->paused || movie->rate == 0)
        return;
    movie->frameHasAudio = false;
    unsigned long played = DevicePlayedSamples(movie);
    long offset = (long)((long long)((long long)movie->frameAudioAt - (long long)played) * 1000 / (long long)movie->rate);
    if (movie->syncCount == 0 || offset < movie->syncMin)
        movie->syncMin = offset;
    if (movie->syncCount == 0 || offset > movie->syncMax)
        movie->syncMax = offset;
    movie->syncSum += offset;
    movie->syncCount++;
    if (offset > 80 || offset < -80)
        movie->syncLate++;
    if (movie->windowCount == 0 || offset < movie->windowMin)
        movie->windowMin = offset;
    if (movie->windowCount == 0 || offset > movie->windowMax)
        movie->windowMax = offset;
    movie->windowCount++;
    // The Mac's play cursor moves in whole ring segments (a quarter of
    // the ring: 500 ms here), so one sample reads up to a segment late;
    // the smallest offset of a window is the one taken just after the
    // cursor moved, within a frame of the true value.
    if (movie->decoded % 150 == 0) {
        RA2Log("bink: sync frame %d: sound %+ld ms against the picture (last %lu frames %+ld..%+ld)",
               movie->decoded, offset, movie->windowCount, movie->windowMin, movie->windowMax);
        movie->windowCount = 0;
    }
}

void StopSound(Movie *movie)
{
    if (movie->sound == NULL)
        return;
    movie->sound->Stop();
    movie->sound->Release();
    movie->sound = NULL;
}

template <class T> inline void Convert(const BinkPicture &p, T *dest, LONG pitch, int x, int y, int w, int h,
                                        const unsigned short *rt, const unsigned short *gt, const unsigned short *bt)
{
    // two rows and two columns share a chroma sample
    for (int row = 0; row < h; row += 2) {
        const unsigned char *y0 = p.plane[0] + row * p.pitch[0];
        const unsigned char *y1 = y0 + p.pitch[0];
        const unsigned char *u = p.plane[1] + (row >> 1) * p.pitch[1];
        const unsigned char *v = p.plane[2] + (row >> 1) * p.pitch[2];
        T *d0 = (T *)((unsigned char *)dest + (y + row) * pitch) + x;
        T *d1 = (T *)((unsigned char *)d0 + pitch);
        bool second = row + 1 < h;
        for (int col = 0; col < w; col += 2) {
            int cu = *u++, cv = *v++;
            int ra = s_aRV[cv] + (kClampOffset << 16);
            int ga = s_aGU[cu] + s_aGV[cv] + (kClampOffset << 16);
            int ba = s_aBU[cu] + (kClampOffset << 16);
            int l = s_aY[y0[col]];
            d0[col] = (T)(rt[(l + ra) >> 16] | gt[(l + ga) >> 16] | bt[(l + ba) >> 16]);
            if (second) {
                l = s_aY[y1[col]];
                d1[col] = (T)(rt[(l + ra) >> 16] | gt[(l + ga) >> 16] | bt[(l + ba) >> 16]);
            }
            if (col + 1 < w) {
                l = s_aY[y0[col + 1]];
                d0[col + 1] = (T)(rt[(l + ra) >> 16] | gt[(l + ga) >> 16] | bt[(l + ba) >> 16]);
                if (second) {
                    l = s_aY[y1[col + 1]];
                    d1[col + 1] = (T)(rt[(l + ra) >> 16] | gt[(l + ga) >> 16] | bt[(l + ba) >> 16]);
                }
            }
        }
    }
}

} // namespace

extern "C" {

const char *BinkGetError(void)
{
    return s_pError;
}

int BinkSetSoundSystem(BINKSNDSYSOPEN open, DWORD param)
{
    s_pDirectSound = (IDirectSound *)open(param);
    return 1;
}

void *BinkOpenDirectSound(DWORD param)
{
    return (void *)param;
}

HBINK BinkOpen(const char *name, DWORD flags)
{
    Movie *movie = (Movie *)calloc(1, sizeof(Movie));
    if (movie == NULL) {
        s_pError = "Out of memory";
        return NULL;
    }
    if (flags & BINKFILEHANDLE) {
        movie->handle = (HANDLE)name;
        movie->ownsHandle = false;
        movie->base = SetFilePointer(movie->handle, 0, NULL, FILE_CURRENT);
    } else {
        movie->handle = CreateFileA(name, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL);
        movie->ownsHandle = true;
        movie->base = 0;
    }
    if (movie->handle == INVALID_HANDLE_VALUE || movie->handle == NULL || movie->base == 0xFFFFFFFFUL) {
        s_pError = "Can't open file";
        free(movie);
        return NULL;
    }
    BinkReader reader;
    reader.read = ReadMovie;
    reader.seek = SeekMovie;
    reader.user = movie;
    movie->file = BinkFile_Open(&reader);
    if (movie->file == NULL) {
        s_pError = "Not a supported Bink file";
        if (movie->ownsHandle)
            CloseHandle(movie->handle);
        free(movie);
        return NULL;
    }
    if (!s_bTables)
        BuildTables();
    movie->bink.Width = BinkFile_Width(movie->file);
    movie->bink.Height = BinkFile_Height(movie->file);
    movie->bink.Frames = BinkFile_Frames(movie->file);
    movie->bink.FrameNum = 1;
    movie->bink.LastFrameNum = 0;
    movie->bink.FrameRate = BinkFile_FrameRate(movie->file);
    movie->bink.FrameRateDiv = BinkFile_FrameRateDiv(movie->file);
    movie->volume = 32768;
    movie->openTick = Now();
    OpenSound(movie);
    RA2Log("bink: opened %lux%lu, %lu frames at %lu/%lu fps, audio %u Hz x%u%s", (unsigned long)movie->bink.Width,
           (unsigned long)movie->bink.Height, (unsigned long)movie->bink.Frames,
           (unsigned long)movie->bink.FrameRate, (unsigned long)movie->bink.FrameRateDiv, movie->rate,
           movie->channels, movie->sound ? "" : " (silent)");
    return &movie->bink;
}

void BinkClose(HBINK bink)
{
    Movie *movie = (Movie *)bink;
    if (movie == NULL)
        return;
    RA2Log("bink: closed at frame %lu of %lu after %lu ms; %lu decodes, %lu ms; %lu copies, %lu ms",
           (unsigned long)bink->FrameNum, (unsigned long)bink->Frames, (unsigned long)(Now() - movie->openTick),
           movie->decodes, movie->decodeMs, movie->copies, movie->copyMs);
    if (movie->syncCount != 0)
        RA2Log("bink: sync over %lu frames: sound %+ld ms on average (%+ld..%+ld), %lu frames beyond 80 ms",
               movie->syncCount, movie->syncSum / (long)movie->syncCount, movie->syncMin, movie->syncMax,
               movie->syncLate);
    StopSound(movie);
    BinkFile_Close(movie->file);
    if (movie->ownsHandle)
        CloseHandle(movie->handle);
    free(movie);
}

void BinkSetVolume(HBINK bink, LONG volume)
{
    Movie *movie = (Movie *)bink;
    movie->volume = volume;
    if (movie->sound)
        movie->sound->SetVolume(DirectSoundVolume(volume));
}

LONG BinkDDSurfaceType(void *surface)
{
    DDPIXELFORMAT format;
    memset(&format, 0, sizeof(format));
    format.dwSize = sizeof(format);
    if (surface == NULL || ((IDirectDrawSurface *)surface)->GetPixelFormat(&format) != DD_OK)
        return -1;
    if (format.dwRGBBitCount != 16)
        return -1;
    return format.dwGBitMask == 0x03E0 ? BINKSURFACE555 : BINKSURFACE565;
}

void BinkGoto(HBINK bink, DWORD frame, LONG flags)
{
    Movie *movie = (Movie *)bink;
    if (frame < 1 || frame > bink->Frames)
        frame = 1;
    bink->FrameNum = frame;
    movie->timing = false; // the next BinkDoFrame starts the clock again
}

int BinkPause(HBINK bink, int pause)
{
    Movie *movie = (Movie *)bink;
    if (pause && !movie->paused) {
        movie->paused = true;
        movie->pauseTick = Now();
        if (movie->sound && movie->soundPlaying)
            movie->sound->Stop();
    } else if (!pause && movie->paused) {
        DWORD away = Now() - movie->pauseTick;
        movie->paused = false;
        movie->startTick += away;
        movie->soundTick += away;
        if (movie->sound && movie->soundPlaying)
            movie->sound->Play(0, 0, DSBPLAY_LOOPING);
    }
    return movie->paused;
}

int BinkDoFrame(HBINK bink)
{
    Movie *movie = (Movie *)bink;
    RA2_PROF_BEGIN(RA2_PROF_VIDEO);
    DWORD started = Now();
    int failed = BinkFile_Decode(movie->file, bink->FrameNum - 1);
    movie->decodeMs += Now() - started;
    movie->decodes++;
    RA2_PROF_END(RA2_PROF_VIDEO);
    if (failed) {
        s_pError = "Decode error";
        RA2Log("bink: frame %lu does not decode", (unsigned long)bink->FrameNum);
    }
    movie->decoded = (int)bink->FrameNum;
    if (!movie->timing) {
        movie->timing = true;
        movie->startTick = Now() - FrameTime(movie, bink->FrameNum);
        if (movie->paused)
            movie->pauseTick = Now();
    }
    QueueAudio(movie);
    bink->LastFrameNum = bink->FrameNum;
    return 0;
}

// After the last frame Bink starts again with frame 1, and so does its
// clock. Without the restart a movie that fell behind at its end (the
// 632x570 menu TV at 800x600 on a G3) found every frame of the next round
// overdue, and Draw_Frame's catch-up loop never returned: the PowerBook
// hung at the TV's loop (m3.3).
void BinkNextFrame(HBINK bink)
{
    if (bink->FrameNum >= bink->Frames) {
        bink->FrameNum = 1;
        ((Movie *)bink)->timing = false;
    } else {
        bink->FrameNum++;
    }
}

int BinkWait(HBINK bink)
{
    Movie *movie = (Movie *)bink;
    if (movie->paused)
        return 1;
    if (!movie->timing)
        return 0;
    if (bink->FrameNum == 1 && movie->decoded == (int)bink->Frames)
        return 0; // looped: the clock starts again with frame 1
    // At the last frame the caller decides (RA2's loops test
    // Is_Finished after Draw_Frame and end or Goto(1) the movie): a movie
    // that fell behind must not catch up through the end into the next
    // round, where its catch-up loop would never return (the menu TV at
    // 800x600 on the PowerBook, m3.3).
    if (bink->FrameNum >= bink->Frames)
        return 1;
    return (long)(Now() - (movie->startTick + FrameTime(movie, bink->FrameNum))) < 0 ? 1 : 0;
}

int BinkCopyToBuffer(HBINK bink, void *dest, LONG pitch, DWORD height, DWORD x, DWORD y, DWORD flags)
{
    Movie *movie = (Movie *)bink;
    BinkPicture picture;
    BinkFile_Picture(movie->file, &picture);
    if (picture.plane[0] == NULL || dest == NULL)
        return 0;
    int w = picture.width, h = picture.height;
    if ((LONG)(x + w) * 2 > pitch)
        w = pitch / 2 - (int)x;
    if (y + (DWORD)h > height)
        h = (int)height - (int)y;
    if (w <= 0 || h <= 0)
        return 0;
    RA2_PROF_BEGIN(RA2_PROF_VIDEO);
    DWORD started = Now();
    if ((flags & BINKSURFACEMASK) == BINKSURFACE555)
        Convert(picture, (unsigned short *)dest, pitch, (int)x, (int)y, w, h, s_aR555, s_aG555, s_aB555);
    else
        Convert(picture, (unsigned short *)dest, pitch, (int)x, (int)y, w, h, s_aR565, s_aG565, s_aB565);
    movie->copyMs += Now() - started;
    movie->copies++;
    Measure_Sync(movie);
    RA2_PROF_END(RA2_PROF_VIDEO);
    return 0;
}

} // extern "C"
