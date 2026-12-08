// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// VoxClass of game.exe 1.006 (0x007156D0..0x007169F0; Vox.CPP in the
// Westwood code base, file name inferred): EVA's speech. EVA.INI's
// [DialogList] names one VoxClass per entry (the vector 0x00AD0930, items
// 0x00AD0934, count 0x00AD0940, in file order: the index triggers refer
// to); each section gives the voice's Volume, Type, Priority and the two
// side's WAV names (Russian=, Allied=). A request goes into one of the
// queues (docs/findings.md "EVA speech (m6.2)"); the speech AI
// (0x00715BA0, from the audio service) plays the next line through the
// "EVA Stream" (0x00AD095C) once the last one has ended and 500 ms have
// passed. The WAV comes from the archives (AUDIO.MIX inside
// LANGUAGE.MIX): the player's side's name (Init_Side_Art stores the side,
// 0x007168C0) plus ".WAV".

#ifndef RA2_VOX_H
#define RA2_VOX_H

class CCINIClass;
class HouseClass;

class VoxClass
{
public:
    // EVA.INI Type= (0x007161E0): how a request queues.
    enum {
        TYPE_STANDARD = 0,          // the one pending line, unless a queue waits
        TYPE_QUEUE = 1,             // the queue of its priority
        TYPE_INTERRUPT = 2,         // stops the line playing and every queue
        TYPE_QUEUED_INTERRUPT = 3   // the first queue the AI takes from
    };
    // EVA.INI Priority=
    enum { PRIORITY_LOW = 0, PRIORITY_NORMAL = 1, PRIORITY_IMPORTANT = 2, PRIORITY_CRITICAL = 3 };
    // +0x48
    enum { STATUS_PLAYING = 0, STATUS_QUEUED = 1, STATUS_IDLE = 2 };

    bool Read_INI(CCINIClass &ini);                    // game.exe 0x007161E0

    static bool Init_Speech(void);                     // game.exe 0x007156D0 (Audio_Init)
    static void Shutdown_Speech(void);                 // game.exe 0x00715780 (Audio_Shutdown)
    static void Clear_Queues(void);                    // game.exe 0x007157B0
    static char const *Name_Of(int index);             // game.exe 0x007158A0
    // __fastcall (ECX index, EDX type, stack priority); -1 takes the
    // voice's own.
    static void Play_Index(int index, int type = -1, int priority = -1);  // game.exe 0x007158C0
    // VoxClass::Play: by name (case-insensitive); an unknown name does
    // nothing.
    static void Play(char const *name, int type = -1, int priority = -1);  // game.exe 0x00715B40
    static void AI(void);                              // game.exe 0x00715BA0
    static void Stop(bool clear);                      // game.exe 0x00715DE0
    static bool Is_Speaking(void);                     // game.exe 0x00715E20
    static void Remove(int index);                     // game.exe 0x00715E80
    static void Set_Speech_Volume(int volume);         // game.exe 0x00715EF0
    static void Clear(void);                           // game.exe 0x00716590
    static void Init(CCINIClass &ini);                 // game.exe 0x007163F0
    static int Index_Of(char const *name);             // game.exe 0x00716640
    static bool Is_Idle(int index);                    // game.exe 0x00716690
    static void Set_Side(int side);                    // game.exe 0x007168C0
    static void Hold(void);                            // game.exe 0x00716940 (inferred name)
    static void Unhold(void);                          // game.exe 0x00716950 (inferred name)
    static void Suspend(void);                         // game.exe 0x00716980 (Play_Movie)
    static void Reset(void);                           // game.exe 0x007169A0
    static void Resume(void);                          // game.exe 0x007169F0 (Play_Movie)
    static int Count(void);
    // The loop House::AI inlines before a win or a loss (0x004E42B8,
    // 0x004E43F4): Game::CallBack while EVA speaks, at most `ticks` of
    // the 60 Hz system timer.
    static void Wait(int ticks);

    char Name[0x28];   // +0x00 the section name (EVA_...)
    float Volume;      // +0x28 Volume= (1.0; read, not used by the exe)
#if RA2_YURI
    char Yuri[9];      // gamemd.exe +0x2C Yuri= (side 2)
    char Russian[9];   // gamemd.exe +0x35
    char Allied[9];    // gamemd.exe +0x3E
#else
    char Russian[9];   // +0x2C Russian= (Soviet side)
    char Allied[9];    // +0x35 Allied=
#endif
    int Priority;      // +0x40 NORMAL
    int Type;          // +0x44 STANDARD
    int Status;        // +0x48 STATUS_*
};

// game.exe 0x004F52B0 (HouseClass::IsControlledByCurrentPlayer): in a
// multiplayer session the player's house, in a campaign a human or
// player-controlled house (+0x134 / +0x135). Kept here as a free
// function (the EVA call sites ask it).
bool Vox_Is_Current_Player(HouseClass const *house);

// game.exe 0x00715B40 (VoxClass::Play) with the voice's own type and
// priority: the name the m5 call sites use.
void EVA_Speak(char const *name);

#endif
