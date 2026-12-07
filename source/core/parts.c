#include <string.h>
#include "parts.h"

static bool is(const char *path, const char *tid, const char *rest) {
    return !strncmp(path, tid, 16) && (!rest || !strcmp(path + 16, rest));
}

int part_of(const char *path) {
    if (strlen(path) < 17 || path[16] != '/') return -1;
    if (is(path, "010000000000081E", NULL)) return PART_BASE;
    if (is(path, "0100000000001000", "/romfs/sound/qlaunch.bfsar")) return PART_SND_HOME;
    if (is(path, "0100000000001000", "/romfs/lyt/Entrance.szs")) return PART_LOCK;
    if (is(path, "0100000000001000", "/romfs/lyt/Set.szs")) return PART_SETTINGS;
    if (is(path, "0100000000001000", NULL)) return PART_HOME;
    // myPage.bfsar: the basic build mutes the page's own opening sound (PART_USER); with
    // PART_SND_USER it is made from the successor's sounds instead (prosnd_mypage, muted too)
    if (is(path, "0100000000001013", NULL)) return PART_USER;
    if (is(path, "010000000000100C", NULL)) {
        if (!strncmp(path + 16, "/romfs/sound/", 13)) return PART_SND_OVERLAY;
        if (!strcmp(path + 16, "/romfs/lyt/MiniSet.szs")) return PART_QUICK;
        if (!strcmp(path + 16, "/romfs/lyt/OverlayNotification.szs")) return PART_NOTIFY;
        return PART_POWER;                                         // SleepMenu, Curtain
    }
    if (is(path, "0100000000001003", NULL)) return PART_CONTROLLER;
    if (is(path, "010000000000100D", NULL)) return PART_ALBUM;
    if (is(path, "0100000000001008", NULL)) return PART_KEYBOARD;
    if (is(path, "0100000000001007", NULL)) return PART_USERSEL;
    if (is(path, "0100000000001006", "/romfs/sound/netConnect.bfsar")) return PART_SND_HOME;   // Wi-Fi settings
    static const char *other[] = {"0100000000001002", "0100000000001004", "0100000000001005",
                                  "0100000000001006", "0100000000001009", "0100000000001012"};
    for (unsigned i = 0; i < sizeof other / sizeof *other; i++) if (is(path, other[i], NULL)) return PART_OTHER;
    return -1;
}
