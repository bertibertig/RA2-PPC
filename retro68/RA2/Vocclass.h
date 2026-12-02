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
class AudioController;
struct AudioEventTypeClass;
struct AudioEventClass;
struct CoordStruct;

class VocClass
{
public:
    explicit VocClass(char const *name);          // game.exe 0x00713810
    bool Read_INI(CCINIClass &ini);               // game.exe 0x007138D0

    static void Init(CCINIClass &ini);            // game.exe 0x00714540
    static void Clear(void);                      // game.exe 0x00714860
    static int Find_Index(char const *name);      // game.exe 0x00714940
    // __fastcall (ECX index, EDX pan; stack volume 0..1, controller):
    // the event, which starts on the next audio service pass. With a
    // controller that holds an event of the same sound, that event takes
    // the new levels instead (a different sound's event stops).
    static AudioEventClass *Play_Global(int index, int pan, float volume, AudioController *controller = 0);  // game.exe 0x00713DB0
    // __fastcall (ECX index, EDX coordinate; stack controller): the sound
    // at a place on the map, its volume and pan from the tactical view
    // (Tactical_Volume); nothing when it is too far off.
    static AudioEventClass *Play_At(int index, CoordStruct const &coord, AudioController *controller = 0);  // game.exe 0x00713E60
    // game.exe 0x00713F30 (__fastcall coordinate, pan out; stack type):
    // the volume (0..1, 0 = not heard) and pan (0..0x4000) of a sound of
    // `type` at `coord` for the tactical view.
    static float Tactical_Volume(CoordStruct const &coord, int &pan, AudioEventTypeClass *type);
    // game.exe 0x007141B0 (__fastcall coordinate, controller): the
    // controller's sound takes the levels of `coord` again; a sound that
    // loops for ever starts again when it was not heard.
    static AudioEventClass *Update_At(CoordStruct const &coord, AudioController *controller);
    // game.exe 0x00714290 (YRpp PlayIndexAtPos; __fastcall index,
    // coordinate; stack flags): the sound at a place it keeps (the
    // controller list 0x00AD07D0): the service pass follows the view and
    // starts a loop again; Stop_At ends it.
    static AudioEventClass *Play_At_Pos(int index, CoordStruct const &coord, unsigned flags);
    // game.exe 0x007143B0 (__fastcall coordinate, flags): every kept
    // sound at `coord` with one of `flags` ends.
    static void Stop_At(CoordStruct const &coord, unsigned flags);
    // game.exe 0x00714410: every kept sound stops (a scenario's end).
    static void Clear_Positional(void);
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

// The VocClass index the Rules object holds at `rules_offset` ([AudioVisual]
// and [CrateRules] sound keys, see Vocclass.cpp's table), -1 when none.
int Rules_Sound(int rules_offset);

// VocClass::PlayAt of the Rules sound at `rules_offset`.
AudioEventClass *Play_Rules_Sound_At(int rules_offset, CoordStruct const &coord, AudioController *controller = 0);

// 0x007D88D6 (inferred name AllowVoice): the unit responses (select, move,
// attack) speak only while it is set; the loops over the selection clear
// it after the first object and set it again at their end.
extern bool AllowVoice;


#endif
