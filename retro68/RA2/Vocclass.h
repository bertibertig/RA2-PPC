// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// VocClass of game.exe 1.006 (VocClass.CPP in the Westwood code base,
// file name inferred): the sound effects of SOUND.INI. Each [SoundList]
// entry is one VocClass holding an audio event type (Audioevt.cpp); the
// vector 0x00AD0818 (items 0x00AD081C, count 0x00AD0828) keeps them in
// file order, which is the index Rules and the game refer to.

#ifndef RA2_VOCCLASS_H
#define RA2_VOCCLASS_H

class CCINIClass;
struct AudioEventTypeClass;
struct AudioEventClass;

class VocClass
{
public:
    explicit VocClass(char const *name);          // game.exe 0x00713810
    bool Read_INI(CCINIClass &ini);               // game.exe 0x007138D0

    static void Init(CCINIClass &ini);            // game.exe 0x00714540
    static void Clear(void);                      // game.exe 0x00714860
    static int Find_Index(char const *name);      // game.exe 0x00714940
    // __fastcall (ECX index, EDX pan; stack volume 0..1, controller):
    // the event, which starts on the next audio service pass. The
    // AudioController argument (positional and looping sounds) is not
    // ported; the front end passes none.
    static AudioEventClass *Play_Global(int index, int pan, float volume);  // game.exe 0x00713DB0
    static void Service(void);                    // game.exe 0x00714330
    static void Pause_All(void);                  // game.exe 0x007144B0
    static void Resume_All(void);                 // game.exe 0x007144F0
    // Port only (perf, Phase 5): the samples of sound `index` read now.
    static void Preload(int index);

    AudioEventTypeClass *Type;  // +0x00
};

// Part of Rules::Process (0x00647E60; the reads at 0x006444F4..): the
// sound indices of [AudioVisual] the front end plays, kept by their offset
// in the Rules object (0x00839848) until RulesClass is ported. Every
// field defaults to -1 (0x00640DBC).
void Rules_Read_Audio_Visual(CCINIClass &ini);

// VocClass::PlayGlobal of the index the exe reads from the Rules object
// at `rules_offset` (0x180 GUIMainButtonSound, 0x18C GUIOpenSound, 0x190
// GUICloseSound, 0x194 GUIMoveOutSound, 0x198 GUIMoveInSound, 0x19C/0x1A0
// GUICombo{Open,Close}Sound, 0x1A4 GUICheckboxSound, 0x5E4
// MessageCharTyped, 0x62C GenericClick, 0x630 GenericBeep, 0x670
// ShellButtonSlideSound). `pan` 0x2000 is the centre.
void Play_Rules_Sound(int rules_offset, int pan, float volume);

#endif
