// The parts of 2on1 UI a user can choose. Layout files split by screen (each file holds every style
// change for its screen, so styles cannot be chosen one by one); the system palette goes with any
// layout part. The sound parts are made from the user's own successor files (2on1 UI Pro).
#pragma once
#include <stdbool.h>
#include <stdint.h>

enum {
    PART_BASE,                                   // system palette (ColorTable): with any layout part
    PART_HOME, PART_LOCK, PART_SETTINGS, PART_USER, PART_QUICK, PART_NOTIFY, PART_POWER,
    PART_CONTROLLER, PART_ALBUM, PART_KEYBOARD, PART_USERSEL, PART_OTHER,
    PART_SND_HOME, PART_SND_USER, PART_SND_OVERLAY,   // Pro
    PART_ICONS,                                  // Pro: successor icons on the chosen screens
    PART_HUD,                                    // Pro: successor clock / battery digits there
    PART_COUNT
};
#define PART_BIT(p) (1u << (p))
#define PARTS_LAYOUT 0x1ffeu                      // PART_HOME..PART_OTHER
#define PARTS_SOUND (PART_BIT(PART_SND_HOME) | PART_BIT(PART_SND_USER) | PART_BIT(PART_SND_OVERLAY))
#define PARTS_PRO (PARTS_SOUND | PART_BIT(PART_ICONS) | PART_BIT(PART_HUD))

// Part of a file '<tid>/romfs/...' in the data pack, or -1 if it is not one 2on1 installs.
// (Pro sound files: PART_SND_*; myPage.bfsar is PART_USER, PART_SND_USER replaces it.)
int part_of(const char *path);
