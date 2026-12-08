// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// LoadProgressManager of game.exe 1.006 (LdPrgMgr.cpp): the loading screen
// of the skirmish and multiplayer games (the campaign's picture and texts
// come from the scenario; not ported yet), and the bars ProgressScreen.cpp
// draws over it.

#include "LdPrgMgr.h"

#include <stdio.h>
#include <string.h>

#include <windows.h>

#include "Bitfont.h"
#include "Ccini.h"
#include "Convert.h"
#include "Dialog.h"
#include "Dsurface.h"
#include "Externs.h"
#include "Gdlgsupp.h"
#include "Gscreen.h"
#include "Mixfile.h"
#include "Ownrdraw.h"
#include "Pcx.h"
#include "ProgressScreen.h"
#include "Session.h"
#include "Shape.h"
#include "Shell.h"
#include "Stringtable.h"
#include "ra2_platform.h"

LoadProgressManager *LoadProgress;
extern int SinglePlayerChoice;  // 0x00A72C68 (Init.cpp; the observer palette's test)

namespace {

#if RA2_YURI
char const LdPrgMgrFile[] = "D:\\ra2mdpost\\LdPrgMgr.cpp";
#else
char const LdPrgMgrFile[] = "D:\\Ra2\\LdPrgMgr.cpp";
#endif

// The resolutions the layout knows (0x007ADD68.., 0x007ADD74..).
int const Width640 = 640;
int const Width800 = 800;
int const Height600 = 600;

// The country texts by country index (USA .. Russia), with the exe's
// LdPrgMgr.cpp lines (CSF labels read through StringTable::LoadString).
struct CountryText {
    char const *Shape;      // "ls%s<name>.shp" (%s "640" or "800")
    char const *Name;       // lines 0xA7..0xB7
    int NameLine;
    char const *Title;      // lines 0xE5..0xF5 (the country's special unit)
    int TitleLine;
    char const *Brief;      // lines 0x116..0x126
    int BriefLine;
};
#if RA2_YURI
// gamemd.exe 0x00552D60: the same texts with YR's lines, the country 9
// (YuriCountry: ls%syuri.shp, Name:YURI), and Libya's brief under the
// label "LoadBrief:Lybia" (sic, 0x00829928).
enum { COUNTRY_TEXTS = 10 };
CountryText const Countries[COUNTRY_TEXTS] = {
    {"ls%sustates.shp", "Name:Americans", 0xB7, "Name:Para", 0xF7, "LoadBrief:USA", 0x12A},
    {"ls%skorea.shp", "Name:Alliance", 0xB9, "Name:BEAGLE", 0xF9, "LoadBrief:Korea", 0x12C},
    {"ls%sfrance.shp", "Name:French", 0xBB, "Name:GTGCAN", 0xFB, "LoadBrief:French", 0x12E},
    {"ls%sgermany.shp", "Name:Germans", 0xBD, "Name:TNKD", 0xFD, "LoadBrief:Germans", 0x130},
    {"ls%sukingdom.shp", "Name:British", 0xBF, "Name:SNIPE", 0xFF, "LoadBrief:British", 0x132},
    {"ls%slibya.shp", "Name:Africans", 0xC1, "Name:DTRUCK", 0x101, "LoadBrief:Lybia", 0x134},
    {"ls%siraq.shp", "Name:Arabs", 0xC3, "Name:DESO", 0x103, "LoadBrief:Iraq", 0x136},
    {"ls%scuba.shp", "Name:Confederation", 0xC5, "Name:TERROR", 0x105, "LoadBrief:Cuba", 0x138},
    {"ls%srussia.shp", "Name:Russians", 0xC7, "Name:TTNK", 0x107, "LoadBrief:Russia", 0x13A},
    {"ls%syuri.shp", "Name:YuriCountry", 0xC9, "Name:YURI", 0x109, "LoadBrief:YuriCountry", 0x13C},
};
// gamemd.exe 0x0072B530: the loading palette by country (names
// 0x00844C0C..0x00844C30; the observer's MPLSOBS.PAL).
char const *const CountryPalettes[COUNTRY_TEXTS] = {
    "MPLSU.PAL", "MPLSK.PAL", "MPLSF.PAL", "MPLSG.PAL", "MPLSUK.PAL",
    "MPLSL.PAL", "MPLSI.PAL", "MPLSC.PAL", "MPLSR.PAL", "MPYLS.PAL",
};
int const ObserverNameLine = 0xB2;
int const LoadingLine = 0x365;

// gamemd.exe 0x00696F10 (game.exe 0x0066E290) on the first node: its
// country, -2 while it is random.
int Player_Country(void)
{
    if (SessionPlayerCount <= 0)
        return SessionSide;
    PlayerNodeStruct const &node = SessionPlayers[0];
    return node.CountryEx != -2 ? node.Country : -2;
}
#else
enum { COUNTRY_TEXTS = 9 };
CountryText const Countries[COUNTRY_TEXTS] = {
    {"ls%sustates.shp", "Name:Americans", 0xA7, "Name:Para", 0xE5, "LoadBrief:USA", 0x116},
    {"ls%skorea.shp", "Name:Alliance", 0xA9, "Name:BEAGLE", 0xE7, "LoadBrief:Korea", 0x118},
    {"ls%sfrance.shp", "Name:French", 0xAB, "Name:GTGCAN", 0xE9, "LoadBrief:French", 0x11A},
    {"ls%sgermany.shp", "Name:Germans", 0xAD, "Name:TNKD", 0xEB, "LoadBrief:Germans", 0x11C},
    {"ls%sukingdom.shp", "Name:British", 0xAF, "Name:SNIPE", 0xED, "LoadBrief:British", 0x11E},
    {"ls%slibya.shp", "Name:Africans", 0xB1, "Name:DTRUCK", 0xEF, "LoadBrief:Libya", 0x120},
    {"ls%siraq.shp", "Name:Arabs", 0xB3, "Name:DESO", 0xF1, "LoadBrief:Iraq", 0x122},
    {"ls%scuba.shp", "Name:Confederation", 0xB5, "Name:TERROR", 0xF3, "LoadBrief:Cuba", 0x124},
    {"ls%srussia.shp", "Name:Russians", 0xB7, "Name:TTNK", 0xF5, "LoadBrief:Russia", 0x126},
};
int const ObserverNameLine = 0xA2;
int const LoadingLine = 0x2ED;
#endif

}  // namespace

// game.exe 0x004FF050 (inferred name): a colour scheme's HSV (0..255
// each) as R | G << 8 | B << 16. Also used by ColorScheme.cpp.
unsigned HSV_To_RGB(int h, int s, int v)
{
    unsigned values[7];
    unsigned f = (unsigned)(h * 6) % 255;
    values[0] = 0;
    values[1] = (unsigned)v;
    values[2] = (unsigned)v;
    values[3] = ((255 - (f * s) / 255) * v) / 255;
    values[4] = (unsigned)(((255 - s) * v) / 255);
    values[5] = values[4];
    values[6] = ((255 - ((255 - f) * s) / 255) * v) / 255;
    unsigned sector = (unsigned)(h * 6) / 255;
    unsigned r = sector > 4 ? sector - 4 : sector + 2;
    unsigned b = r > 4 ? r - 4 : r + 2;
    unsigned g = b > 4 ? b - 4 : b + 2;
    return values[r] | values[g] << 8 | values[b] << 16;
}

namespace {

// A colour scheme of rules [Colors] "h,s,v" (ColorScheme::Find 0x00663D30
// over the schemes RulesClass::Read_Colors 0x00647E60 made; the rules
// readers are not ported, so the INI is read here).
unsigned Scheme_Color(char const *name)
{
    char text[64];
    int h = 0;
    int s = 0;
    int v = 0;
    if (RuleINI != 0 && RuleINI->Get_String("Colors", name, "", text, sizeof(text)) > 0)
        sscanf(text, "%d,%d,%d", &h, &s, &v);
    return HSV_To_RGB(h, s, v);
}

// The exe turns the colour into the 16-bit pixel and back (0x00536ED0)
// before DrawWideText turns it into the pixel again; the port passes the
// colour, which gives the same pixel.
unsigned Quantized(unsigned rgb)
{
    return rgb;
}

RECT LTRB(Rect const &rect)
{
    RECT result;
    result.left = rect.X;
    result.top = rect.Y;
    result.right = rect.X + rect.Width;
    result.bottom = rect.Y + rect.Height;
    return result;
}

// 0x006F1B00 (__fastcall rect, amount): the rectangle moved by `amount`
// and shrunk by twice that (-4 grows it by 4 on each side).
Rect Inset(Rect rect, int amount)
{
    rect.X += amount;
    rect.Y += amount;
    rect.Width -= amount * 2;
    rect.Height -= amount * 2;
    return rect;
}

// game.exe 0x00536C70 (__fastcall text, surface): the shade behind a text
// at x, y (wrapped at `width`; the whole width with `full`), aligned by
// `flags` (1 centre, 2 right).
void Shade_Text(wchar_t const *text, Surface *surface, int x, int y, int width, int flags, bool full)
{
    int w = 0;
    int h = 0;
    if (BitFont::Instance != 0)
        BitFont::Instance->GetTextDimension(text, &w, &h, width);
    if (full)
        w = width;
    Rect rect;
    rect.X = x;
    rect.Y = y;
    rect.Width = w;
    rect.Height = h;
    if (flags & 1)
        rect.X = (width - w) / 2 + x;
    else if (flags & 2)
        rect.X = x - w + width;
    OwnerDraw::Shade_Rect(Inset(rect, -4), surface, 0, 0x9F);
}

// game.exe 0x00536D30: the text in `rect` (flags as DrawWideText's).
void Draw_Text(wchar_t const *text, Surface *surface, Rect const &rect, unsigned color, int flags)
{
    RECT box = LTRB(rect);
    OwnerDraw::DrawWideText(surface, text, &box, BitFont::Instance, color, flags, 0xC, 0, 0, 0);
}

// The 640/800 positions, centred on larger screens (0x00536B80 and the
// like).
Rect Layout_Rect(int x640, int y640, int x800, int y800, int w640, int h640, int w800, int h800)
{
    Rect rect;
    bool is640 = ScreenRect.Width == Width640;
    rect.X = is640 ? x640 : x800;
    rect.Y = is640 ? y640 : y800;
    rect.Width = is640 ? w640 : w800;
    rect.Height = is640 ? h640 : h800;
    if (ScreenRect.Width >= Width800) {
        rect.X += (ScreenRect.Width - Width800) / 2;
        rect.Y += (ScreenRect.Height - Height600) / 2;
    }
    return rect;
}

} // namespace

// game.exe 0x00535910
void LoadProgressManager::Create(void)
{
    if (LoadProgress == 0)
        LoadProgress = new LoadProgressManager;
}

// game.exe 0x00536E20 (and the delete of the object)
void LoadProgressManager::Destroy(void)
{
    delete LoadProgress;
    LoadProgress = 0;
}

LoadProgressManager::LoadProgressManager(void) :
    LoadMix(0),
#if RA2_YURI
    LoadMDMix(0),
#endif
    Convert(0),
    Palette(0),
    Picture(0),
    PictureAllocated(false),
    Screen(0),
    Country(0),
    Side(0)
{
}

LoadProgressManager::~LoadProgressManager(void)
{
    if (PictureAllocated && Picture != 0)
        operator delete(Picture);
    Picture = 0;
    // 0x006F2510 / 0x006F26D0: the loading palettes freed.
    delete Convert;
    Convert = 0;
    operator delete(Palette);
    Palette = 0;
    delete LoadMix;
    LoadMix = 0;
#if RA2_YURI
    delete LoadMDMix;
    LoadMDMix = 0;
#endif
    delete Screen;
    Screen = 0;
}

// game.exe 0x00535B90; the palette is 0x006F25C0's (MPLS.PAL, or
// MPLSOBS.PAL when 0x00A72C68 is set). The campaign's (0x006F24A0) is not
// ported.
void LoadProgressManager::Load_Art(void)
{
#if RA2_YURI
    // gamemd.exe 0x00552CC0: LOADMD.MIX first (log "loadmd.MIX").
    if (LoadMDMix == 0) {
        RA2Log("loadmd.MIX");
        LoadMDMix = new MixFileClass("LOADMD.MIX", &FastKey);
    }
#endif
    if (LoadMix == 0) {
        LoadMix = new MixFileClass("LOAD.MIX", &FastKey);
    }
    if (SessionType == 0) {
        RA2Log("unported: the campaign's loading palette (0x006F24A0)");
        return;
    }
    delete Convert;
    Convert = 0;
    operator delete(Palette);
    Palette = 0;
#if RA2_YURI
    // gamemd.exe 0x0072B530: the player's country's palette (0x00696F10).
    int country = Player_Country();
    char const *palette = "MPLS.PAL";
    if (SinglePlayerChoice != 0)
        palette = "MPLSOBS.PAL";
    else if (country >= 0 && country < COUNTRY_TEXTS)
        palette = CountryPalettes[country];
    Create_Convert_From_File(palette, &Palette, &Convert);
#else
    Create_Convert_From_File(SinglePlayerChoice != 0 ? "MPLSOBS.PAL" : "MPLS.PAL", &Palette, &Convert);
#endif
}

// game.exe 0x005359E0 (the layout) and 0x00535AB0 (the bars' position).
void LoadProgressManager::Bar_Position(int *x, int *y) const
{
    // 0x006F1AE0 copies the point of the layout (+0x18, +0x1C): the
    // screen's 640 x 480 or 800 x 600 part, centred.
    int width = ScreenRect.Width != Width640 ? Width800 : Width640;
    int height = ScreenRect.Width != Width640 ? Height600 : 480;
    int left = (ScreenRect.Width - width) / 2;
    int top = (ScreenRect.Height - height) / 2;
    if (ScreenRect.Width == Width640) {
        *x = left + 0xC;
        *y = top + 0x100;
    } else {
        *x = left + 0x10;
        *y = top + 0x141;
    }
}

// game.exe 0x00535B60
int LoadProgressManager::Bar_Width(void) const
{
    if (SessionType == 0)
        return -1;
    return ScreenRect.Width != Width640 ? 0x146 + 0x50 : 0x146;
}

// game.exe 0x00535BF0 (the skirmish and multiplayer half)
void LoadProgressManager::Draw_Screen(void)
{
    delete Screen;
    Screen = new BSurface(ScreenRect.Width, ScreenRect.Height, 2);
    // The fill is the pixel of the colour at 0x00AB6841 (0 until the rules
    // set it; not traced).
    Screen->Fill(0);
    if (SessionType == 0) {
        RA2Log("unported: the campaign's loading screen (0x00535BF0, Scen +0x2420/+0x23E0)");
        return;
    }
    // 0x0066E290: the player's country; the observer (-3) has its own.
#if RA2_YURI
    // gamemd.exe 0x00552D60: the first node's country (0x00696F10).
    bool observer = SessionSide == -3 || SessionSideEx == -3;
    Country = observer ? -3 : Player_Country();
#else
    bool observer = SessionSide == -3 || SessionSideEx == -3;
    Country = observer ? -3 : SessionSide;
#endif
    char name[64];
    char const *resolution = ScreenRect.Width != Width640 ? "800" : "640";
    if (observer)
        sprintf(name, "ls%sobs.shp", resolution);
    else if (Country >= 0 && Country < COUNTRY_TEXTS)
        sprintf(name, Countries[Country].Shape, resolution);
    else
        name[0] = 0;
    if (PictureAllocated && Picture != 0)
        operator delete(Picture);
    Picture = 0;
    PictureAllocated = false;
    if (name[0] != 0)
        Picture = (SHPStruct *)Load_Whole_File_Ex(name, &PictureAllocated);
    int width = ScreenRect.Width != Width640 ? Width800 : Width640;
    int height = ScreenRect.Width != Width640 ? Height600 : 480;
    Point2D origin;
    origin.X = (ScreenRect.Width - width) / 2;
    origin.Y = (ScreenRect.Height - height) / 2;
    Rect window = Screen->Get_Rect();
    if (Picture != 0 && Convert != 0)
        CC_Draw_Shape(Screen, Convert, Picture, 0, origin, window, SHAPE_0x400, 0, 0, 0, 1000, 0, 0, 0, 0);
    else
        RA2Log("LoadProgressManager: %s missing", name);

    // The text colour: AlliedLoad, SovietLoad, LightGrey for the observer
    // (0x0061EE80).
    unsigned color = Quantized(Scheme_Color(observer ? "LightGrey" : Side == 0 ? "AlliedLoad" : "SovietLoad"));

    // The country's name, right-aligned in 200 x 20 at (0x181, 0x1B4).
    wchar_t const *text = 0;
    if (observer)
        text = StringTable::LoadString("Name:Observer", 0, LdPrgMgrFile, ObserverNameLine);
    else if (Country >= 0 && Country < COUNTRY_TEXTS)
        text = StringTable::LoadString(Countries[Country].Name, 0, LdPrgMgrFile, Countries[Country].NameLine);
    Rect rect = Layout_Rect(0x181, 0x1B4, 0x215, 0x221, 200, 0x14, 200, 0x14);
    if (text != 0) {
        Shade_Text(text, Screen, rect.X, rect.Y, 200, 2, false);
        Draw_Text(text, Screen, rect, color, 2);
    }
    if (!observer && Country >= 0 && Country < COUNTRY_TEXTS) {
        // The title, upper-cased (a-z and 0xE0..0xFE), at (0x10, 0x48).
        wchar_t title[0x80];
        text = StringTable::LoadString(Countries[Country].Title, 0, LdPrgMgrFile, Countries[Country].TitleLine);
        int i = 0;
        for (; text != 0 && text[i] != 0 && i < 0x7F; i++) {
            unsigned ch = (unsigned short)text[i];
            if ((ch > 0x60 && ch < 0x7B) || (ch > 0xDF && ch < 0xFF))
                ch -= 0x20;
            title[i] = (wchar_t)ch;
        }
        title[i] = 0;
        rect = Layout_Rect(0x10, 0x48, 0x14, 0x5A, 200, 0x14, 200, 0x14);
        // 0x00536870: the title in the colour at 0x00AB6841 (the fill's,
        // black here), not the side's.
        Draw_Text(title, Screen, rect, 0, 0);
        // The description in its box (0x00536B80), shaded across the box.
        text = StringTable::LoadString(Countries[Country].Brief, 0, LdPrgMgrFile, Countries[Country].BriefLine);
        rect = Layout_Rect(0x10, 0x7E, 0x14, 0x9E, 0x13E, 0x68, 0x18E, 0x82);
        Shade_Text(text, Screen, rect.X, rect.Y, rect.Width, 0, true);
        Draw_Text(text, Screen, rect, color, 0);
    }
    // "Wird geladen..." (0x00536C00).
    text = StringTable::LoadString("GUI:LoadingEx", 0, LdPrgMgrFile, LoadingLine);
    rect = Layout_Rect(0x10, 0xEB, 0x14, 300, 200, 0x14, 200, 0x14);
    Shade_Text(text, Screen, rect.X, rect.Y, rect.Width, 0, false);
    Draw_Text(text, Screen, rect, color, 0);
}

// game.exe 0x00620050 / 0x0061FC20 / 0x0061F8F0 / 0x0061FB70 (the
// single-bar case of the campaign and the skirmish; the multiplayer rows
// and the dialog window case are not ported). Drawn onto the hidden
// surface, then shown; LoadProgressMgr::vf0 (0x00536EA0) then copies the
// clean screen back onto the hidden surface for the next step.
void LoadProgressManager::Draw_Bars(ProgressScreenClass &progress, int x, int y)
{
    Surface *hidden = (Surface *)HiddenSurface;
    if (hidden == 0 || progress.BarShape == 0)
        return;
    double fraction = progress.Get_Percent(0);
    bool flag = progress.BarFlag != 0;
    // The bar's frame and the flag (Flag_Of 0x004D1120 of the player's
    // country).
    Rect frame = SHP_Get_Frame_Bounds(progress.BarShape, 0);
    int barwidth = frame.Width;
    int barheight = frame.Height;
    BSurface *flagpicture = flag ? Flag_Of(Country) : 0;
    int flagwidth = flagpicture != 0 ? flagpicture->Get_Width() : 0;
    int flagheight = flagpicture != 0 ? flagpicture->Get_Height() : 0;
    int lineheight = BitFont::Instance != 0 ? BitFont::Instance->Get_Line_Height() : 0;
    // 0x0061F280: the row's height.
    int rowheight = flagheight;
    if (rowheight < barheight + 6)
        rowheight = barheight + 6;
    if (rowheight < lineheight)
        rowheight = lineheight;
    int width = progress.BarWidth != -1 ? progress.BarWidth : 0;
    int rowy = y;
    if (flag) {
        Rect shade;
        shade.X = x;
        shade.Y = rowy;
        shade.Width = width;
        shade.Height = rowheight + 4;
        OwnerDraw::Shade_Rect(shade, hidden, 0, 0x9F);
    }
    rowheight += 4;
    // 0x0061F8F0: the bar's outline in the player's colour, then the
    // filled part of the bar shape.
    // The player's colour scheme (0x006715D0 maps the session colour to
    // the scheme index; the schemes, rules [Colors], are not ported): its
    // base colour (the scheme +0x308 through 0x004FF050) is the [Colors]
    // entry of the multiplayer colour of that combo colour (inferred from
    // the combo colours and the ref's pixels; DarkBlue gives the ref's
    // outline). Other colours fall back to the combo colour.
    static char const *const SchemeNames[8] = {"Gold", "DarkRed", "DarkBlue", "DarkGreen",
                                               "Orange", "DarkSky", "Purple", "Magenta"};
    unsigned playercolor = SessionColor >= 0 && SessionColor < 8 ? Quantized(Scheme_Color(SchemeNames[SessionColor]))
                                                                 : Quantized(Combo_Color(SessionColor));
    int barx = x + 5 + 3;
    int bary = (rowheight - 6 - barheight) / 2 + rowy + 3;
    if (flag) {
        Rect outline;
        // The bar's rectangle inflated by 3 (0x006F1B00).
        outline.X = barx - 3;
        outline.Y = bary - 3;
        outline.Width = barwidth + 6;
        outline.Height = barheight + 6;
        hidden->Draw_Rect(outline, OwnerDraw::Pixel_Of(playercolor));
    }
    Rect window;
    window.X = barx;
    window.Y = bary;
    window.Width = (int)(fraction * barwidth);
    window.Height = barheight;
    Point2D point;
    point.X = 0;
    point.Y = 0;
    // The exe draws the bar with the player's colour scheme's
    // LightConvertClass (the scheme +0x30C; "DarkRed" through 0x00663D30
    // without one) unless Set_Bar_Shape gave a convert. The colour schemes
    // are not ported: the loading screen's convert stands in, so the bar
    // shows its unremapped colours.
    ConvertClass *convert = progress.BarConvert != 0 ? progress.BarConvert : Convert;
    if (window.Width > 0 && convert != 0)
        CC_Draw_Shape(hidden, convert, progress.BarShape, 0, point, window, SHAPE_0x400, 0, 0, 0, 1000, 0, 0, 0, 0);
    // The flag after the bar, then the player's name.
    int namex = x + 0x15 + barwidth;
    if (flagpicture != 0) {
        Rect dest;
        dest.X = namex;
        dest.Y = (rowheight - flagheight) / 2 + rowy;
        dest.Width = flagwidth;
        dest.Height = flagheight;
        PCX::BlitToSurface(dest, *hidden, *flagpicture, OwnerDraw::Pixel_Of(0xFF00FF));
        namex += flagwidth + 10;
    }
    wchar_t playername[0x14];
    int i = 0;
    for (; PlayerHandle[i] != 0 && i < 0x13; i++)
        playername[i] = (wchar_t)(unsigned char)PlayerHandle[i];
    playername[i] = 0;
    // 0x00497B40 (the colour scheme's text print, flags 0x19; not ported):
    // the plain print in the scheme's colour stands in.
    Rect clip = hidden->Get_Rect();
    Point2D at;
    at.X = namex;
    at.Y = rowy + (rowheight - lineheight) / 2;
    Simple_Text_Print_Wide(playername, hidden, clip, at, OwnerDraw::Pixel_Of(playercolor), 0, TPF_NOSHADOW);
    GScreenClass::DoBlit(false, hidden, 0);
    // Port only: the exe's blit to the primary surface shows at once and
    // its audio and mouse threads keep running during the load; the
    // port presents and runs its background tasks from the message pump,
    // which the load does not call. One pass without taking a message
    // (input stays queued, as on Windows).
    RA2PumpWithoutDispatch();
}

// game.exe 0x00536EA0 (LoadProgressMgr::vf0 with 0x11AE): the screen onto
// the hidden surface.
void LoadProgressManager::Restore_Hidden(void)
{
    if (Screen != 0 && HiddenSurface != 0)
        ((Surface *)HiddenSurface)->Copy_From(*Screen, false, true);
}
