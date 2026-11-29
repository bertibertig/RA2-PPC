// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// OptionsClass of game.exe 1.006 (Options.CPP; the one object
// 0x00A40B18). Partial: the [Audio] part of RA2.INI, which the sound
// needs; the game, video and network options follow with their screens.

#ifndef RA2_OPTIONS_H
#define RA2_OPTIONS_H

class OptionsClass
{
public:
    OptionsClass(void);                          // game.exe 0x005D8840 (audio fields)
    void Load_Settings(void);                    // game.exe 0x005D8B00 (the [Audio] part)
    void Apply_Audio(void);                      // game.exe 0x005D95E0 (the audio part)
    void Set_Score_Volume(float volume);         // game.exe 0x005D8980
    void Set_Sound_Volume(float volume, bool feedback);  // game.exe 0x005D89F0
    void Set_Voice_Volume(float volume, bool feedback);  // game.exe 0x005D8A70

    float SoundVolume;        // +0x2C default 0.7
    float VoiceVolume;        // +0x30 default 1.0
    float ScoreVolume;        // +0x34 default 0.5
    bool IsScoreRepeat;       // +0x38
    bool InGameMusic;         // +0x39
    bool IsScoreShuffle;      // +0x3A
    unsigned short SoundLatency;  // +0x3C default 9
};

extern OptionsClass Options;  // 0x00A40B18

#endif
