/* Start-up check of the screen's colour depth; see colorcheck.h. */
#include "colorcheck.h"

#ifdef macintosh

#include <Dialogs.h>
#include <Displays.h>
#include <MacWindows.h>
#include <Palettes.h>
#include <Quickdraw.h>
#include <Video.h>
#include <string.h>

typedef struct {
    unsigned long width, height;
    int found;
} DepthSearch;

static pascal void DepthIterator(void *userData, DMListIndexType index, DMDisplayModeListEntryPtr info)
{
    DepthSearch *search = (DepthSearch *)userData;
    VDResolutionInfoPtr resolution = info->displayModeResolutionInfo;
    DMDepthInfoBlockPtr depths = info->displayModeDepthBlockInfo;
    unsigned long i;

    (void)index;
    if (search->found || resolution == NULL || depths == NULL || info->displayModeSwitchInfo == NULL)
        return;
    if (resolution->csHorizontalPixels != search->width || resolution->csVerticalLines != search->height)
        return;
    for (i = 0; i < depths->depthBlockCount; ++i) {
        DMDepthInfoPtr depth = &depths->depthVPBlock[i];

        if (depth->depthVPBlock != NULL && depth->depthSwitchInfo != NULL &&
            depth->depthVPBlock->vpPixelSize == 16) {
            search->found = 1;
            return;
        }
    }
}

/* Does the main screen's driver list a thousands-of-colors mode of WxH?
   (The same Display Manager list the shells' SwitchDisplay uses.) */
static int HasThousands(GDHandle device, unsigned long width, unsigned long height)
{
    DisplayIDType display;
    DMListIndexType count = 0, index;
    DMListType list = NULL;
    DMDisplayModeListIteratorUPP iterator;
    DepthSearch search;

    memset(&search, 0, sizeof(search));
    search.width = width;
    search.height = height;
    if (DMGetDisplayIDByGDevice(device, &display, false) != noErr ||
        DMNewDisplayModeList(display, kDMModeListPreferStretchedModesMask | kDMModeListPreferSafeModesMask, 0,
                             &count, &list) != noErr)
        return HasDepth(device, 16, 1, 1) != 0 && width == (unsigned long)((**device).gdRect.right -
                                                                            (**device).gdRect.left);
    iterator = NewDMDisplayModeListIteratorUPP(DepthIterator);
    for (index = 0; index < count && !search.found; ++index)
        DMGetIndexedDisplayModeFromList(list, index, 0, iterator, &search);
    DisposeDMDisplayModeListIteratorUPP(iterator);
    DMDisposeList(list);
    return search.found;
}

static void ToPascal(Str255 out, const char *text)
{
    size_t length = strlen(text);

    if (length > 255)
        length = 255;
    out[0] = (unsigned char)length;
    memcpy(out + 1, text, length);
}

/* Texts in Mac Roman: \x8A = ä, \x9A = ö, \x9F = ü, \xD2/\xD3 = quotes. */
#define DE_MILLIONS "Der Bildschirm steht auf \xD2Millionen Farben\xD3."
#define DE_MILLIONS_INFO "Das Spiel zeichnet mit Tausenden Farben; in Millionen wird jedes Bild umgerechnet " \
    "und das Spiel l\x8Auft deutlich langsamer. \xD2Umschalten\xD3 stellt den Bildschirm f\x9Fr das Spiel auf " \
    "Tausende Farben und danach zur\x9F" "ck. (Abschalten: color_check=0 in options.cfg)"
#define DE_NO_THOUSANDS "Der Grafiktreiber bietet keine \xD2Tausende Farben\xD3 an."
#define DE_NO_THOUSANDS_INFO "Das Spiel l\x8Auft trotzdem, aber deutlich langsamer. Abhilfe: den passenden " \
    "Grafiktreiber f\x9Fr diesen Mac installieren (z. B. von seiner Software-CD). (Abschalten: " \
    "color_check=0 in options.cfg)"
#define EN_MILLIONS "The screen is set to \xD2Millions\xD3 of colors."
#define EN_MILLIONS_INFO "The game draws in thousands of colors; in millions every picture is converted " \
    "and the game runs much slower. \xD2Switch\xD3 sets the screen to thousands for the game and back " \
    "afterwards. (Turn off: color_check=0 in options.cfg)"
#define EN_NO_THOUSANDS "The graphics driver offers no \xD2Thousands\xD3 of colors."
#define EN_NO_THOUSANDS_INFO "The game still runs, but much slower. Fix: install the graphics driver " \
    "for this Mac (e.g. from its software CD). (Turn off: color_check=0 in options.cfg)"

/* A caution alert; returns kAlertStdAlertOKButton, ...CancelButton or
   ...OtherButton. otherText NULL: two buttons. */
static short Ask(const char *message, const char *info, const char *okText, const char *cancelText,
                 const char *otherText)
{
    AlertStdAlertParamRec param;
    Str255 messageP, infoP, okP, cancelP, otherP;
    short item = kAlertStdAlertCancelButton;

    ToPascal(messageP, message);
    ToPascal(infoP, info);
    ToPascal(okP, okText);
    ToPascal(cancelP, cancelText);
    if (otherText)
        ToPascal(otherP, otherText);
    memset(&param, 0, sizeof(param));
    param.movable = false;
    param.helpButton = false;
    param.filterProc = NULL;
    param.defaultText = okP;
    param.cancelText = cancelP;
    param.otherText = otherText ? otherP : NULL;
    param.defaultButton = kAlertStdAlertOKButton;
    param.cancelButton = kAlertStdAlertCancelButton;
    param.position = kWindowDefaultPosition;
    InitCursor();
    if (StandardAlert(kAlertCautionAlert, messageP, infoP, &param, &item) != noErr)
        return kAlertStdAlertOKButton; /* no Appearance Manager: go on as before */
    return item;
}

int ColorCheck(unsigned long gameWidth, unsigned long gameHeight, int switchMode, int german,
               int testNoThousands, ColorCheckSwitch switchDisplay, ColorCheckLog log)
{
    GDHandle device = GetMainDevice();
    unsigned long width, height;
    int depth;
    short item;

    if (device == NULL)
        return 1;
    width = (unsigned long)((**device).gdRect.right - (**device).gdRect.left);
    height = (unsigned long)((**device).gdRect.bottom - (**device).gdRect.top);
    depth = (**(**device).gdPMap).pixelSize;
    if (testNoThousands) {
        log("color check: color_check=no_thousands, acting as if the driver had no thousands");
        if (depth == 16)
            depth = 32;
    }
    if (!testNoThousands && switchMode && HasThousands(device, gameWidth, gameHeight)) {
        log("color check: %lux%lu in thousands available (screen %lux%lu, %d bit)", gameWidth, gameHeight,
            width, height, depth);
        return 1;
    }
    if (depth == 16) {
        log("color check: screen %lux%lu in thousands", width, height);
        return 1;
    }
    if (!testNoThousands && HasThousands(device, width, height)) {
        item = german ? Ask(DE_MILLIONS, DE_MILLIONS_INFO, "Umschalten", "Beenden", "Weiter")
                      : Ask(EN_MILLIONS, EN_MILLIONS_INFO, "Switch", "Quit", "Continue");
        if (item == kAlertStdAlertOKButton) {
            log("color check: screen %lux%lu in %d bit; switching to thousands (player)", width, height, depth);
            switchDisplay(width, height);
            return 1;
        }
    } else {
        item = german ? Ask(DE_NO_THOUSANDS, DE_NO_THOUSANDS_INFO, "Weiter", "Beenden", NULL)
                      : Ask(EN_NO_THOUSANDS, EN_NO_THOUSANDS_INFO, "Continue", "Quit", NULL);
        if (item == kAlertStdAlertOKButton)
            item = kAlertStdAlertOtherButton; /* "Continue" */
    }
    if (item == kAlertStdAlertCancelButton) {
        log("color check: screen %lux%lu in %d bit; the player quit", width, height, depth);
        return 0;
    }
    log("color check: screen %lux%lu in %d bit, no thousands%s; the player goes on", width, height, depth,
        !testNoThousands && HasThousands(device, width, height) ? " chosen" : " offered by the driver");
    return 1;
}

#else

int ColorCheck(unsigned long gameWidth, unsigned long gameHeight, int switchMode, int german,
               int testNoThousands, ColorCheckSwitch switchDisplay, ColorCheckLog log)
{
    (void)testNoThousands;
    (void)gameWidth;
    (void)gameHeight;
    (void)switchMode;
    (void)german;
    (void)switchDisplay;
    (void)log;
    return 1;
}

#endif
