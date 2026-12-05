#pragma once
#include <switch.h>

typedef struct {
    u8 header_key[0x20];
    // [index][generation]: index 0 application, 1 ocean, 2 system (NCA header 0x207);
    // generation is 0-based (NCA key generation minus one)
    u8 key_area_key[3][0x20][0x10];
    bool have_header;
    u32 have_kak[3];                       // bit g set = key_area_key[i][g] present
    // on-console derivation (derive.c): key area entries are decrypted by SPL
    bool spl;
    u8 kaek_source[3][0x10];
    bool have_source[3];
} Keys;

// Decrypt one 16-byte NCA key area entry. index = header 0x207, gen = the raw
// NCA key generation, max(header 0x206, 0x220).
Result keys_decrypt_entry(const Keys *k, u8 index, u8 gen, const u8 *enc, u8 *out);

// Read the console's keys from a Lockpick_RCM prod.keys file. Returns false if
// the file is missing or lacks the header key. Keys are never logged.
bool keys_from_file(Keys *k, const char *path);
