// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// GDlgSupp.cpp of game.exe 1.006 (see Gdlgsupp.h). Partial: the
// observer rows of LAN and Westwood Online games (the IPX entries
// 0x00A3FA98, the observer 0x00A72D44; 0x004D2250, line 0x12A) are not
// ported; in a skirmish every row is a player.

#include "Gdlgsupp.h"

#include "Hdata.h"
#if RA2_YURI
#include "Multiplayer.h"
#endif
#include "Ownrdraw.h"
#include "Pcx.h"
#include "Session.h"
#include "Stringtable.h"
#include "ra2_platform.h"

namespace {

char const kFile[] = "D:\\Ra2\\GDlgSupp.cpp";

// The colour table (0x008660D8, 9 x 12 bytes): the abbreviation shown in
// the combo box, its colour (R | G << 8 | B << 16) and the player who has
// it (-1 none). The ninth (grey) is the observers' colour.
struct ColorEntry
{
    wchar_t const *Name;
    COLORREF Color;
    int Owner;
};
int const kColors = 9;
ColorEntry Colors[kColors];

// The combo colours of 1.006 (0x007E6D94; constants of the exe, not in
// the game's INI files): gold, red, blue, green, orange, sky blue,
// purple, pink, grey.
COLORREF const kComboColors[kColors] = {0x0DE2DD, 0x1919FF, 0xE2742A, 0x2ED13E, 0x19A0FF,
                                        0xE6D732, 0xBD2895, 0xEB9AFF, 0x606060};

int Selected_Item(HWND dialog, int id)
{
    return (int)SendDlgItemMessageA(dialog, id, CB_GETCURSEL, 0, 0);
}

// game.exe 0x004D1560 (__fastcall dialog, id): one country combo, hidden
// while it is filled: "Zufällig" (GUI:RandomEx, -2) and every Multiplay
// country by its UI name (data: the house type's index).
void Fill_Country_Combo(HWND dialog, int id)
{
    HWND combo = GetDlgItem(dialog, id);
    BOOL visible = ShowWindow(combo, SW_HIDE);
    SendMessageA(combo, CB_RESETCONTENT, 0, 0);
    SendMessageA(combo, 0x4DE, 0, 7);
    wchar_t const *random = StringTable::LoadString("GUI:RandomEx", 0, kFile, 0x10C);
    LRESULT index = SendMessageA(combo, 0x4C2, 0, (LPARAM)random);
    SendMessageA(combo, CB_SETITEMDATA, (WPARAM)index, -2);
    for (int i = 0; i < HouseTypeClass::Count(); i++) {
        HouseTypeClass *house = HouseTypeClass::Get(i);
        if (!house->Multiplay)
            continue;
        index = SendMessageA(combo, 0x4C2, 0, (LPARAM)house->UINameText);
        SendMessageA(combo, CB_SETITEMDATA, (WPARAM)index, i);
    }
    SendMessageA(combo, 0x4F1, 0, 0);
    SendMessageA(combo, CB_SETCURSEL, 0, 0);
    if (visible)
        ShowWindow(combo, SW_SHOW);
}

// game.exe 0x004D2080 (__fastcall dialog, id): one colour combo, hidden
// while it is filled: "???" (GUI:RandomAsSymbols, -2, no colour) and the
// eight player colours that are free or the player's own (data: the
// table index); the player's own selected.
void Fill_Color_Combo(HWND dialog, int id)
{
    HWND combo = GetDlgItem(dialog, id);
    BOOL visible = ShowWindow(combo, SW_HIDE);
    SendMessageA(combo, CB_RESETCONTENT, 0, 0);
    SendMessageA(combo, 0x4DD, 0, 1);
    SendMessageA(combo, 0x4DE, 0, 9);
    wchar_t const *random = StringTable::LoadString("GUI:RandomAsSymbols", 0, kFile, 0x1F6);
    LRESULT index = SendMessageA(combo, 0x4C2, 0, (LPARAM)random);
    SendMessageA(combo, CB_SETITEMDATA, (WPARAM)index, -2);
    SendMessageA(combo, 0x498, (WPARAM)index, -1);
    int player = Color_Combo_Player(id);
    LRESULT own = 0;
    for (int i = 0; i < kColors - 1; i++) {
        int owner = Colors[i].Owner;
        if (owner != player && owner != -1)
            continue;
        index = SendMessageA(combo, 0x4C2, 0, (LPARAM)Colors[i].Name);
        SendMessageA(combo, 0x498, (WPARAM)index, (LPARAM)Colors[i].Color);
        SendMessageA(combo, CB_SETITEMDATA, (WPARAM)index, i);
        if (owner == player)
            own = index;
    }
    SendMessageA(combo, CB_SETCURSEL, (WPARAM)own, 0);
    SendMessageA(combo, 0x4F1, 0, 0);
    if (visible)
        ShowWindow(combo, SW_SHOW);
}

} // namespace

// The flag of a country (game.exe 0x004D1120, __fastcall country): the
// PCX that Preload_Dialog_Background loaded.
BSurface *Flag_Of(int country)
{
#if RA2_YURI
    // gamemd.exe 0x00844AE8..: the country 9 (YuriCountry) is yrii.pcx.
    static char const *const flags[] = {"usai.pcx", "japi.pcx", "frai.pcx", "geri.pcx", "gbri.pcx",
                                        "djbi.pcx", "arbi.pcx", "lati.pcx", "rusi.pcx", "yrii.pcx"};
#else
    static char const *const flags[] = {"usai.pcx", "japi.pcx", "frai.pcx", "geri.pcx", "gbri.pcx",
                                        "djbi.pcx", "arbi.pcx", "lati.pcx", "rusi.pcx"};
#endif
    int const count = (int)(sizeof(flags) / sizeof(flags[0]));
    char const *name = 0;
    if (country == -2)
        name = "rani.pcx";
    else if (country == -3)
        name = "obsi.pcx";
    else if (country >= 0 && country < count)
        name = flags[country];
    return name != 0 ? PCX::Instance.GetSurface(name) : 0;
}

namespace {

// game.exe 0x005E1F30 (inferred name Set_Static_Image, __fastcall
// window, surface): the static shows `image` (effect 2).
void Set_Static_Image(HWND window, void *image)
{
    OwnerDrawData *data = OwnerDraw::Find_Data(window);
    if (data == 0)
        return;
    data->Effect = 2;
    data->Image = image;
    InvalidateRect(window, NULL, TRUE);
}

void Refill_Color_Combos(HWND dialog)
{
    for (int player = 0; player < 8; player++)
        Fill_Color_Combo(dialog, Color_Combo(player));
}

} // namespace

int Country_Combo(int player)
{
    static int const ids[8] = {0x6A1, 0x510, 0x513, 0x51E, 0x514, 0x51F, 0x520, 0x521};
    return player >= 0 && player < 8 ? ids[player] : -1;
}

int Color_Combo(int player)
{
    static int const ids[8] = {0x6A2, 0x522, 0x523, 0x524, 0x525, 0x526, 0x527, 0x528};
    return player >= 0 && player < 8 ? ids[player] : -1;
}

int Flag_Picture(int player)
{
    return player >= 0 && player < 8 ? 0x6DA + player : -1;
}

int Country_Combo_Player(int id)
{
    for (int player = 0; player < 8; player++)
        if (Country_Combo(player) == id)
            return player;
    return -1;
}

int Color_Combo_Player(int id)
{
    for (int player = 0; player < 8; player++)
        if (Color_Combo(player) == id)
            return player;
    return -1;
}

void Fill_Country_Combos(HWND dialog)
{
    for (int player = 0; player < 8; player++)
        Fill_Country_Combo(dialog, Country_Combo(player));
}

unsigned Combo_Color(int color)
{
    if (color < 0 || color >= kColors)
        return 0;
    return kComboColors[color];
}

void Init_Color_Table(void)
{
    static char const *const labels[kColors] = {"GUI:GoldAbbrev",    "GUI:RedAbbrev",    "GUI:BlueAbbrev",
                                                "GUI:GreenAbbrev",   "GUI:OrangeAbbrev", "GUI:SkyBlueAbbrev",
                                                "GUI:PurpleAbbrev",  "GUI:PinkAbbrev",   "GUI:GrayAbbrev"};
    for (int i = 0; i < kColors; i++) {
        Colors[i].Name = StringTable::LoadString(labels[i], 0, kFile, 0x1C7 + i);
        Colors[i].Color = kComboColors[i];
        Colors[i].Owner = -1;
    }
}

void Fill_Color_Combos(HWND dialog)
{
    Refill_Color_Combos(dialog);
}

void Select_Session_Country(HWND dialog, int player)
{
    int value = SessionSide;
    if (SessionSideEx == -2 || SessionSideEx == -3)
        value = SessionSideEx;
    int id = Country_Combo(player);
    HWND combo = GetDlgItem(dialog, id);
    BOOL visible = ShowWindow(combo, SW_HIDE);
    LRESULT count = SendDlgItemMessageA(dialog, id, CB_GETCOUNT, 0, 0);
    for (int i = 0; i < count; i++)
        if (SendDlgItemMessageA(dialog, id, CB_GETITEMDATA, (WPARAM)i, 0) == value) {
            SendDlgItemMessageA(dialog, id, CB_SETCURSEL, (WPARAM)i, 0);
            break;
        }
    if (visible)
        ShowWindow(combo, SW_SHOW);
    Show_Flag(dialog, Country_Combo_Player(id));
}

void Select_Session_Color(HWND dialog, int player)
{
    int value = SessionColorEx == -2 ? -2 : SessionColor;
    Select_Color(dialog, Color_Combo(player), value);
}

void Select_Country(HWND dialog, int id, int value)
{
    HWND combo = GetDlgItem(dialog, id);
    BOOL visible = ShowWindow(combo, SW_HIDE);
    LRESULT count = SendDlgItemMessageA(dialog, id, CB_GETCOUNT, 0, 0);
    for (int i = 0; i < count; i++)
        if (SendDlgItemMessageA(dialog, id, CB_GETITEMDATA, (WPARAM)i, 0) == value) {
            SendDlgItemMessageA(dialog, id, CB_SETCURSEL, (WPARAM)i, 0);
            break;
        }
    if (visible)
        ShowWindow(combo, SW_SHOW);
    Show_Flag(dialog, Country_Combo_Player(id));
}

void Show_Flag(HWND dialog, int player)
{
    HWND flag = GetDlgItem(dialog, Flag_Picture(player));
    int country = Country_Of(dialog, Country_Combo(player));
    Set_Static_Image(flag, Flag_Of(country));
}

void Select_Color(HWND dialog, int id, int value)
{
    HWND combo = GetDlgItem(dialog, id);
    BOOL visible = ShowWindow(combo, SW_HIDE);
    int player = Color_Combo_Player(id);
    for (int i = 0; i < kColors; i++)
        if (Colors[i].Owner == player) {
            Colors[i].Owner = -1;
            break;
        }
    LRESULT count = SendDlgItemMessageA(dialog, id, CB_GETCOUNT, 0, 0);
    for (int i = 0; i < count; i++) {
        LRESULT data = SendDlgItemMessageA(dialog, id, CB_GETITEMDATA, (WPARAM)i, 0);
        if (data == value) {
            SendDlgItemMessageA(dialog, id, CB_SETCURSEL, (WPARAM)i, 0);
            if (data != -2 && data >= 0 && data < kColors)
                Colors[data].Owner = player;
            break;
        }
    }
    if (visible)
        ShowWindow(combo, SW_SHOW);
    Refill_Color_Combos(dialog);
}

void Color_Changed(HWND dialog, int id)
{
    int player = Color_Combo_Player(id);
    for (int i = 0; i < kColors; i++)
        if (Colors[i].Owner == player) {
            Colors[i].Owner = -1;
            break;
        }
    int value = Color_Of(dialog, id);
    if (value != -2 && value >= 0 && value < kColors)
        Colors[value].Owner = player;
    Refill_Color_Combos(dialog);
}

int Country_Of(HWND dialog, int id, int item)
{
    if (item == -1)
        item = Selected_Item(dialog, id);
    return (int)SendDlgItemMessageA(dialog, id, CB_GETITEMDATA, (WPARAM)item, 0);
}

int Color_Of(HWND dialog, int id, int item)
{
    if (item == -1)
        item = Selected_Item(dialog, id);
    return (int)SendDlgItemMessageA(dialog, id, CB_GETITEMDATA, (WPARAM)item, 0);
}

#if RA2_YURI
// --- Yuri's Revenge: start positions and teams --------------------------
namespace {

char const kFileMD[] = "D:\\ra2mdpost\\GDlgSupp.cpp";

struct StartEntry
{
    wchar_t const *Name;
    int Owner;  // the player, -1 free, -2 not on this map
};
int const kStarts = 9;
StartEntry Starts[kStarts];   // 0x008B3F30 (label +0, owner +8)
wchar_t const *TeamNames[4];  // 0x008B3FC0.. (12-byte stride in the exe)

// gamemd.exe 0x004E50C0 (__fastcall dialog, id): one start combo, hidden
// while it is filled: "???" (GUI:RandomAsSymbols, -2), then the first
// eight positions that are free or the player's own; the own selected.
void Fill_Start_Combo(HWND dialog, int id)
{
    HWND combo = GetDlgItem(dialog, id);
    BOOL visible = ShowWindow(combo, SW_HIDE);
    SendMessageA(combo, CB_RESETCONTENT, 0, 0);
    SendMessageA(combo, 0x4DD, 0, 1);
    SendMessageA(combo, 0x4DE, 0, 9);
    wchar_t const *random = StringTable::LoadString("GUI:RandomAsSymbols", 0, kFileMD, 0x341);
    LRESULT index = SendMessageA(combo, 0x4C2, 0, (LPARAM)random);
    SendMessageA(combo, CB_SETITEMDATA, (WPARAM)index, -2);
    int player = Start_Combo_Player(id);
    LRESULT own = 0;
    for (int i = 0; i < kStarts - 1; i++) {
        int owner = Starts[i].Owner;
        if (owner != player && owner != -1)
            continue;
        index = SendMessageA(combo, 0x4C2, 0, (LPARAM)Starts[i].Name);
        SendMessageA(combo, CB_SETITEMDATA, (WPARAM)index, i);
        if (owner == player)
            own = index;
    }
    SendMessageA(combo, CB_SETCURSEL, (WPARAM)own, 0);
    SendMessageA(combo, 0x4F1, 0, 0);
    if (visible)
        ShowWindow(combo, SW_SHOW);
}

// gamemd.exe 0x004E5B60 (__fastcall dialog, id): one team combo: "---"
// (GUI:NoneAsSymbols, -2) when the mode's vtable +0x2C is negative (no
// MustAlly), then A..D (0..3); the first item selected.
void Fill_Team_Combo(HWND dialog, int id)
{
    HWND combo = GetDlgItem(dialog, id);
    BOOL visible = ShowWindow(combo, SW_HIDE);
    SendMessageA(combo, CB_RESETCONTENT, 0, 0);
    SendMessageA(combo, 0x4DD, 0, 1);
    SendMessageA(combo, 0x4DE, 0, 9);
    MPGameModeClass *mode = MP_Game_Mode_Or_First(SessionGameModeID);  // 0x005E2F80
    if (mode != 0 && mode->Must_Ally_Team() < 0) {
        wchar_t const *none = StringTable::LoadString("GUI:NoneAsSymbols", 0, kFileMD, 0x45F);
        LRESULT index = SendMessageA(combo, 0x4C2, 0, (LPARAM)none);
        SendMessageA(combo, CB_SETITEMDATA, (WPARAM)index, -2);
    }
    for (int i = 0; i < 4; i++) {
        LRESULT index = SendMessageA(combo, 0x4C2, 0, (LPARAM)TeamNames[i]);
        SendMessageA(combo, CB_SETITEMDATA, (WPARAM)index, i);
    }
    SendMessageA(combo, CB_SETCURSEL, 0, 0);
    SendMessageA(combo, 0x4F1, 0, 0);
    if (visible)
        ShowWindow(combo, SW_SHOW);
}

int Combo_Data(HWND dialog, int id, int item)
{
    if (item == -1)
        item = Selected_Item(dialog, id);
    return (int)SendDlgItemMessageA(dialog, id, CB_GETITEMDATA, (WPARAM)item, 0);
}

void Release_Start(int player)
{
    for (int i = 0; i < kStarts; i++)
        if (Starts[i].Owner == player) {
            Starts[i].Owner = -1;
            break;
        }
}

} // namespace

int Start_Combo(int player)
{
    static int const ids[8] = {0x6A3, 0x6A4, 0x6A5, 0x6A6, 0x6A7, 0x6A8, 0x6AA, 0x6AB};
    return player >= 0 && player < 8 ? ids[player] : -1;
}

int Team_Combo(int player)
{
    return player >= 0 && player < 8 ? 0x76D + player : -1;
}

int Start_Combo_Player(int id)
{
    for (int player = 0; player < 8; player++)
        if (Start_Combo(player) == id)
            return player;
    return -1;
}

int Team_Combo_Player(int id)
{
    for (int player = 0; player < 8; player++)
        if (Team_Combo(player) == id)
            return player;
    return -1;
}

void Init_Start_Table(void)
{
    static wchar_t const *const labels[kStarts] = {L"1", L"2", L"3", L"4", L"5", L"6", L"7", L"8", L"0"};
    for (int i = 0; i < kStarts; i++) {
        Starts[i].Name = labels[i];
        Starts[i].Owner = -1;
    }
}

void Reset_Start_Table(int count)
{
    for (int i = 0; i < kStarts; i++)
        Starts[i].Owner = i < count ? -1 : -2;
}

void Fill_Start_Combos(HWND dialog)
{
    for (int player = 0; player < 8; player++)
        Fill_Start_Combo(dialog, Start_Combo(player));
}

void Select_Start(HWND dialog, int id, int value)
{
    HWND combo = GetDlgItem(dialog, id);
    BOOL visible = ShowWindow(combo, SW_HIDE);
    int player = Start_Combo_Player(id);
    Release_Start(player);
    LRESULT count = SendDlgItemMessageA(dialog, id, CB_GETCOUNT, 0, 0);
    for (int i = 0; i < count; i++) {
        LRESULT data = SendDlgItemMessageA(dialog, id, CB_GETITEMDATA, (WPARAM)i, 0);
        if (data == value) {
            SendDlgItemMessageA(dialog, id, CB_SETCURSEL, (WPARAM)i, 0);
            if (data >= 0 && data < kStarts)
                Starts[data].Owner = player;
            break;
        }
    }
    if (visible)
        ShowWindow(combo, SW_SHOW);
    Fill_Start_Combos(dialog);
}

void Start_Changed(HWND dialog, int id)
{
    int player = Start_Combo_Player(id);
    Release_Start(player);
    int value = Start_Of(dialog, id);
    if (value >= 0 && value < kStarts)
        Starts[value].Owner = player;
    Fill_Start_Combos(dialog);
}

void Init_Team_Labels(void)
{
    static char const *const labels[4] = {"LETTER_A", "LETTER_B", "LETTER_C", "LETTER_D"};
    for (int i = 0; i < 4; i++)
        TeamNames[i] = StringTable::LoadString(labels[i], 0, kFileMD, 0x437 + i);
}

void Fill_Team_Combos(HWND dialog)
{
    for (int player = 0; player < 8; player++)
        Fill_Team_Combo(dialog, Team_Combo(player));
}

// The exe also notes the player in the team table (0x008B3FC8); nothing
// reads it in a skirmish.
void Select_Team(HWND dialog, int id, int value)
{
    HWND combo = GetDlgItem(dialog, id);
    BOOL visible = ShowWindow(combo, SW_HIDE);
    LRESULT count = SendDlgItemMessageA(dialog, id, CB_GETCOUNT, 0, 0);
    for (int i = 0; i < count; i++)
        if (SendDlgItemMessageA(dialog, id, CB_GETITEMDATA, (WPARAM)i, 0) == value) {
            SendDlgItemMessageA(dialog, id, CB_SETCURSEL, (WPARAM)i, 0);
            break;
        }
    if (visible)
        ShowWindow(combo, SW_SHOW);
}

int Start_Of(HWND dialog, int id, int item)
{
    return Combo_Data(dialog, id, item);
}

int Team_Of(HWND dialog, int id, int item)
{
    return Combo_Data(dialog, id, item);
}
#endif

wchar_t const *Country_Tool_Tip(int country)
{
    static char const *const labels[9] = {"STT:PlayerSideAmerica", "STT:PlayerSideKorea",   "STT:PlayerSideFrance",
                                          "STT:PlayerSideGermany", "STT:PlayerSideBritain", "STT:PlayerSideLibya",
                                          "STT:PlayerSideIraq",    "STT:PlayerSideCuba",    "STT:PlayerSideRussia"};
    if (country == -2)
        return StringTable::LoadString("STT:PlayerSideRandom", 0, kFile, 0xE7);
    if (country == -3)
        return StringTable::LoadString("STT:PlayerSideObserver", 0, kFile, 0xE9);
    if (country >= 0 && country < 9)
        return StringTable::LoadString(labels[country], 0, kFile, 0xEB + country * 2);
    return 0;
}

wchar_t const *Color_Tool_Tip(int color)
{
    static char const *const labels[9] = {"STT:PlayerColorGold",    "STT:PlayerColorRed",    "STT:PlayerColorBlue",
                                          "STT:PlayerColorGreen",   "STT:PlayerColorOrange", "STT:PlayerColorSkyBlue",
                                          "STT:PlayerColorPurple",  "STT:PlayerColorPink",   "STT:PlayerColorObserver"};
    if (color == -2)
        return StringTable::LoadString("STT:PlayerColorRandom", 0, kFile, 0x1AD);
    if (color >= 0 && color < 9)
        return StringTable::LoadString(labels[color], 0, kFile, 0x1AF + color * 2);
    return 0;
}
