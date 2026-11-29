// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// SessionClass of game.exe 1.006 (see Session.h).

#include "Session.h"

#include "Ccini.h"
#include "Externs.h"
#include "ra2_platform.h"

bool SendDelay = false;          // 0x00A40188
int PortNumberOverride = 0;      // 0x00A4025C

// game.exe 0x0066F3A0 (inferred name). Partial: of the settings it reads
// from RA2.INI (sides and houses through Rules, [MultiPlayer] Handle,
// Color, Side, GameMode, PhoneIndex, the skirmish/LAN/WOL preferences,
// [SerialDefaults], [InitStrings], [PhoneBook]; 0x005BA280 on the IPX
// manager 0x00A71B18) only SendDelay and PortNumberOverride
// (0x0066F4C6..0x0066F508) are ported.
void Session_Read_MultiPlayer_Settings(void)
{
    RA2Log("unported: Session multiplayer settings (0x0066F3A0) except SendDelay and PortNumberOverride");
    SendDelay = RA2INI.Get_Bool("MultiPlayer", "SendDelay", false);
    PortNumberOverride = RA2INI.Get_Int("MultiPlayer", "PortNumberOverride", 0);
}
