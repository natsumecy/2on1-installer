// 2on1 UI Pro inputs: the user's own successor files in one folder (sdmc:/switch/2on1/ns2 on the console).
// Opens each, decompresses it (zstd) and checks that what Pro uses is there (names from
// ns2_need.h, generated from 2on1-ui). Nothing here ships any successor content.
#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

enum { NS2_FONT, NS2_LAYOUT, NS2_SYS_SND, NS2_OVL_SND, NS2_NFILES };
extern const char *const NS2_FILE_NAMES[NS2_NFILES];     // file names inside the folder

typedef enum { NS2_ABSENT, NS2_BAD, NS2_INCOMPLETE, NS2_OK } Ns2State;

typedef struct {
    Ns2State state[NS2_NFILES];
    int missing[NS2_NFILES];                             // needed items not found
    char detail[NS2_NFILES][96];                         // first problem, for the user
} Ns2Report;

bool ns2_folder_exists(const char *dir);
// true when every file is NS2_OK.
bool ns2_check(const char *dir, Ns2Report *r);
// zstd frame(s) -> malloc'd buffer (for the later steps too).
bool ns2_unzstd(const uint8_t *in, size_t n, uint8_t **out, size_t *on);
// jet_hud TrueType bytes (malloc'd) from the decompressed font archive.
bool ns2_font_ttf(const uint8_t *sarc, size_t n, uint8_t **ttf, size_t *tn);
// File `name` of a SARC archive (no copy), or NULL.
const uint8_t *ns2_member(const uint8_t *d, size_t n, const char *name, size_t *mn);
