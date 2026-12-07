/* RA2 PPC, GNU General Public License version 3 (LICENSE). */
/* RA2 PPC: SIZE resource of the application (memory partition, Apple
   Events: without isHighLevelEventAware AESend fails with -903). */
#include "Types.r"
#include "Processes.r"

resource 'SIZE' (-1) {
    reserved,
    acceptSuspendResumeEvents,
    reserved,
    canBackground,
    doesActivateOnFGSwitch,
    backgroundAndForeground,
    dontGetFrontClicks,
    ignoreChildDiedEvents,
    is32BitCompatible,
    isHighLevelEventAware,   /* Apple Events: SDL's handlers; ShellExecuteA sends 'odoc' */
    onlyLocalHLEvents,
    notStationeryAware,
    dontUseTextEditServices,
    reserved,
    reserved,
    reserved,
    /* preferred / minimum partition (Phase 8, docs/requirements.md): a
       640x480 battle uses ~87 MB, 1024x768 ~94 MB (2.4-2.9 MB of 96 MB
       left); 120 MB leaves room for 1024x768 and large maps, 96 MB is
       the least that plays at 640x480. */
    120 * 1024 * 1024,
    96 * 1024 * 1024
};
