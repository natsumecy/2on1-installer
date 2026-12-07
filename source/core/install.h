#pragma once
#include "pack.h"
#include "parts.h"

// Install / uninstall / restore on an SD card root ("sdmc:" on the console, a folder in tests).
typedef bool (*StockReader)(void *ctx, const PackTarget *t, uint8_t **data, size_t *n, const char **why);
typedef void (*ProgressFn)(void *ctx, int done, int total, const char *what);

typedef struct {
    const char *root;
    Sha1Fn sha1;
    StockReader read; void *read_ctx;
    ProgressFn progress; void *progress_ctx;
    const char *stamp;       // backup folder name, e.g. "20261205-021500"
    bool pro_strict;         // Pro files must equal the reference build (tests)
    const char *system;      // system version, e.g. "23.5.0": written into each new backup (info.txt)
} Env;

enum { STATE_NONE = 0, STATE_BASIC = 1, STATE_OTHER = 2 };
// STATE_BASIC: installed by this app; STATE_OTHER: 2on1 (or other) files present at our paths.
int install_state(const Env *e, const Pack *p);

// What the Pro parts are made from: the user's successor sound archives (decompressed BARS) for
// PART_SND_*, the pictures drawn from the successor's icons for PART_ICONS.
// PART_HUD needs the HUD font renderer.
struct Ns2Art;
struct Ns2Hud;
typedef struct { const uint8_t *sys, *ovl; size_t sys_n, ovl_n; const struct Ns2Art *art; struct Ns2Hud *hud; } ProInputs;

// Everything this app keeps on the SD card (backups, install marker, staging; main.c adds the settings
// and the user's Switch 2 files): <root>/switch/2on1 (until 0.2.1: <root>/2on1, moved there at start-up).
#define DATA_DIR "switch/2on1"

// Build the chosen parts (PART_BIT mask; PART_BASE goes with any layout part) into
// <root>/switch/2on1/staging first (nothing changes if a build fails), back up every managed file to
// <root>/switch/2on1/backups/<stamp>/, remove them all (parts not chosen go back to stock), move the new
// files in. pro may be NULL when no Pro part is chosen. PART_ICONS / PART_HUD change the chosen screens only.
bool install_parts(const Env *e, const Pack *p, uint32_t parts, const ProInputs *pro, const char **why);
// Every layout part.
bool install_basic(const Env *e, const Pack *p, const char **why);
// Parts recorded by the last install of this app (PARTS_LAYOUT for older installs), 0 if none.
uint32_t installed_parts(const Env *e);
// Back up, then remove every managed file (back to the stock look).
bool uninstall_all(const Env *e, const Pack *p, const char **why);
// Remove managed files, then copy back the files of backup <name>.
bool restore_backup(const Env *e, const Pack *p, const char *name, const char **why);
// Delete backup <name>; <root>/switch/2on1 itself goes when nothing is left in it.
bool delete_backup(const Env *e, const char *name, const char **why);
// Backup folder names, newest first. Returns the count (at most max).
// System version a backup was made on ("" if it was made before backups recorded it).
void backup_system(const Env *e, const char *name, char *out, size_t n);
int list_backups(const Env *e, char names[][32], int max);
