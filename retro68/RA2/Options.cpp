// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// OptionsClass of game.exe 1.006 (see Options.h).

#include "Options.h"

#include "Audio.h"
#include "Ccini.h"
#include "Rawfile.h"
#include "Theme.h"
#include "Vocclass.h"
#include "ra2_platform.h"

OptionsClass Options;  // 0x00A40B18

namespace {

// The exe clamps with one compare: 1.0 and above become 1.0.
float At_Most_One(float value)
{
    return value >= 1.0f ? 1.0f : value;
}

} // namespace

// game.exe 0x005D8840 (the audio fields; the rest of the object is not
// ported yet).
OptionsClass::OptionsClass(void)
    : SoundVolume(0.7f), VoiceVolume(1.0f), ScoreVolume(0.5f), IsScoreRepeat(false), InGameMusic(true),
      IsScoreShuffle(false), SoundLatency(9)
{
}

// game.exe 0x005D8B00 (the [Audio] part): the exe reads RA2.INI through
// the INI object 0x00839740 that WinMain loaded; the port reads the file
// again here. Each volume goes to its fader at once.
void OptionsClass::Load_Settings(void)
{
    RawFileClass file("RA2.INI");
    CCINIClass ini;
    ini.Load(file, false);

    SoundVolume = At_Most_One((float)ini.Get_Double("Audio", "SoundVolume", SoundVolume));
    if (SoundAttribs != 0)
        SoundAttribs->Volume.Set((int)(SoundVolume * 16384.0f));
    RA2Log("SoundVolume = %f", SoundVolume);

    VoiceVolume = At_Most_One((float)ini.Get_Double("Audio", "VoiceVolume", VoiceVolume));
    // 0x00715EF0 (the speech volume, ftol(volume * 255)): not ported.
    if (VoiceAttribs != 0)
        VoiceAttribs->Volume.Set((int)(VoiceVolume * 16384.0f));
    RA2Log("VoiceVolume = %f", VoiceVolume);

    ScoreVolume = At_Most_One((float)ini.Get_Double("Audio", "ScoreVolume", ScoreVolume));
    if (ScoreAttribs != 0)
        ScoreAttribs->Volume.Set((int)(ScoreVolume * 16384.0f));
    Theme.Set_Volume((int)(ScoreVolume * 255.0));
    RA2Log("ScoreVolume = %f", ScoreVolume);

    IsScoreRepeat = ini.Get_Bool("Audio", "IsScoreRepeat", IsScoreRepeat);
    Theme.IsRepeat = IsScoreRepeat;
    RA2Log("ScoreRepeat is %s", IsScoreRepeat ? "on" : "off");
    IsScoreShuffle = ini.Get_Bool("Audio", "IsScoreShuffle", IsScoreShuffle);
    Theme.IsShuffle = IsScoreShuffle;
    RA2Log("ScoreShuffle is %s", IsScoreShuffle ? "on" : "off");
    InGameMusic = ini.Get_Bool("Audio", "InGameMusic", InGameMusic);
    SoundLatency = (unsigned short)ini.Get_Int("Audio", "SoundLatency", SoundLatency);
    RA2Log("Emulated sound card latency default = %d", SoundLatency);
}

// game.exe 0x005D95E0 (the audio part; 0x0067B880 and 0x006D79C0 at its
// end are not ported).
void OptionsClass::Apply_Audio(void)
{
    SoundVolume = At_Most_One(SoundVolume);
    if (SoundAttribs != 0)
        SoundAttribs->Volume.Set((int)(SoundVolume * 16384.0f));
    VoiceVolume = At_Most_One(VoiceVolume);
    if (VoiceAttribs != 0)
        VoiceAttribs->Volume.Set((int)(VoiceVolume * 16384.0f));
    ScoreVolume = At_Most_One(ScoreVolume);
    if (ScoreAttribs != 0)
        ScoreAttribs->Volume.Set((int)(ScoreVolume * 16384.0f));
    Theme.Set_Volume((int)(ScoreVolume * 255.0));
    Theme.IsRepeat = IsScoreRepeat;
    Theme.IsShuffle = IsScoreShuffle;
}

// game.exe 0x005D8980
void OptionsClass::Set_Score_Volume(float volume)
{
    ScoreVolume = volume < 1.0f ? volume : 1.0f;
    if (ScoreAttribs != 0)
        ScoreAttribs->Volume.Set((int)(ScoreVolume * 16384.0f));
    Theme.Set_Volume((int)(ScoreVolume * 255.0));
}

// game.exe 0x005D89F0: with `feedback`, Rules' GenericBeep (+0x630) plays.
void OptionsClass::Set_Sound_Volume(float volume, bool feedback)
{
    SoundVolume = volume < 1.0f ? volume : 1.0f;
    if (SoundAttribs != 0)
        SoundAttribs->Volume.Set((int)(SoundVolume * 16384.0f));
    if (feedback)
        Play_Rules_Sound(0x630, 0x2000, 1.0f);
}

// game.exe 0x005D8A70. Partial: the speech volume (0x00715EF0) and the
// feedback (a voice line) are not ported.
void OptionsClass::Set_Voice_Volume(float volume, bool feedback)
{
    (void)feedback;
    VoiceVolume = volume < 1.0f ? volume : 1.0f;
    if (VoiceAttribs != 0)
        VoiceAttribs->Volume.Set((int)(VoiceVolume * 16384.0f));
}
