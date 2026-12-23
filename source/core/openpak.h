#pragma once
#include "buf.h"

// OpenPak icons on the 2on1 HOME menu.
//
// OpenPak replaces the eShop and Online buttons in memory, but leaves ResidentMenu.szs alone once a
// file on the SD card overrides it, which 2on1 does. So the installer draws the icons of the user's
// own OpenPak install into the ResidentMenu.szs it builds. No OpenPak code or artwork is in this
// repository: everything is read from OPENPAK_BRAND on the console at install time.
#define OPENPAK_BRAND "atmosphere/config/openpak/qlaunch_brand.bin"
#define OPENPAK_HOME  "0100000000001000/romfs/lyt/ResidentMenu.szs"

// Replaces *szs (a built ResidentMenu.szs) with a copy that shows the OpenPak icons. Returns false
// and leaves *szs as it is when brand or szs is not what is expected.
bool openpak_brand_home(const uint8_t *brand, size_t brand_n, uint8_t **szs, size_t *szs_n);
