#pragma once
#include <switch.h>

typedef struct {
    u8 header_key[0x20];
    u8 key_area_key_system[0x20][0x10];   // indexed by key generation (0-based)
    bool have_header;
    u32 have_kak;                          // bit i set = key_area_key_system[i] present
} Keys;

// Read the console's keys from a Lockpick_RCM prod.keys file. Returns false if
// the file is missing or lacks the header key. Keys are never logged.
bool keys_from_file(Keys *k, const char *path);
