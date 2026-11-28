// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// Logged stand-ins for the front end's sounds (Vocclass.h). File name
// inferred; VocClass's own code (0x00713xxx) is Phase 3 m3.3.

#include "Vocclass.h"

#include "ra2_platform.h"

// game.exe 0x00713DB0 stand-in: each Rules sound is logged once.
void Play_Rules_Sound(int rules_offset, int priority, float volume)
{
    static int logged[16];
    static int count = 0;
    for (int i = 0; i < count; i++)
        if (logged[i] == rules_offset)
            return;
    if (count < 16)
        logged[count++] = rules_offset;
    RA2Log("unported (m3.3): VocClass::PlayGlobal 0x00713DB0, sound Rules+0x%X, priority 0x%X, volume %d%%",
           rules_offset, priority, (int)(volume * 100.0f));
}

// game.exe 0x00406EA0 stand-in: no audio object yet.
void Audio_Service(void)
{
    static bool logged = false;
    if (!logged) {
        RA2Log("unported (m3.3): audio service 0x00406EA0");
        logged = true;
    }
}
