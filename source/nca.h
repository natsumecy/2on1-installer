#pragma once
#include <switch.h>
#include "keys.h"

// A RomFS inside a built-in system NCA, read through ncm and decrypted here.
typedef struct {
    NcmContentStorage *cs;
    NcmContentId cid;
    u8 key[0x10];          // section AES-CTR key
    u8 ctr_hi[8];          // upper half of the counter
    u64 base;              // NCA offset of the RomFS (section start + IVFC level 6)
    u64 dir_meta, file_meta, data;   // RomFS table offsets, relative to base
    u8 *dirs, *files;      // the two metadata tables
    u64 dirs_size, files_size;
    u8 key_index, key_gen; // from the header, for the report
} Romfs;

// Opens section 0's RomFS. On failure *stage names the step that failed.
Result romfs_open(Romfs *r, NcmContentStorage *cs, const NcmContentId *cid, const Keys *k, const char **stage);
void romfs_close(Romfs *r);
// Reads a whole file ("/lyt/Set.szs"). Caller frees *out.
Result romfs_read(Romfs *r, const char *path, u8 **out, u64 *size);
// Calls fn with the path of every file ("/lyt/Set.szs").
void romfs_list(const Romfs *r, void (*fn)(void *ctx, const char *path), void *ctx);
