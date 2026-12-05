// 2on1 UI installer: builds the basic version of 2on1 UI from this console's own system files
// and installs it (with a backup), restores a backup, or removes 2on1.
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <switch.h>
#include "keys.h"
#include "nca.h"
#include "derive.h"
#include "ui.h"
#include "core/install.h"

#define ACCENT RGB(0x33, 0xc7, 0xff)
#define CARD RGB(0x2c, 0x2c, 0x2e)
#define CARD_HI RGB(0x3a, 0x3a, 0x3c)
#define TEXT RGB(0xf2, 0xf2, 0xf7)
#define DIM RGB(0x98, 0x98, 0x9f)
#define WARN RGB(0xff, 0x9f, 0x0a)
#define BAD RGB(0xff, 0x45, 0x3a)
#define DATA_MIN 0x0100000000000800ULL
#define DATA_MAX 0x0100000000000FFFULL

typedef enum { S_MAIN, S_CONFIRM_INSTALL, S_CONFIRM_REMOVE, S_BACKUPS, S_CONFIRM_RESTORE, S_CONFIRM_DELETE, S_RESTART, S_ERROR } Screen;

static Keys g_keys;
static Pack g_pack;
static uint8_t *g_pack_data;
static NcmContentMetaDatabase g_db;
static NcmContentStorage g_cs;
static Romfs g_rom;
static u64 g_rom_tid;
static char g_fw[32], g_status[128], g_message[256], g_backups[16][32];
static int g_nbackups, g_state, g_sel, g_backup_sel;
static Screen g_screen;
static bool g_fw_ok;

static void sha1_fn(void *d, const void *s, size_t n) { sha1CalculateHash(d, s, n); }

// ---- reading stock files from the system NCAs ----
static bool read_stock(void *ctx, const PackTarget *t, uint8_t **data, size_t *n, const char **why) {
    (void)ctx;
    if (t->tid != g_rom_tid) {
        if (g_rom_tid) romfs_close(&g_rom);
        g_rom_tid = 0;
        NcmContentMetaKey key;
        NcmContentId cid;
        if (R_FAILED(ncmContentMetaDatabaseGetLatestContentMetaKey(&g_db, &key, t->tid)) ||
            R_FAILED(ncmContentMetaDatabaseGetContentIdByType(&g_db, &cid, &key,
                     t->tid >= DATA_MIN && t->tid <= DATA_MAX ? NcmContentType_Data : NcmContentType_Program))) {
            *why = "system title not found"; return false;
        }
        if (R_FAILED(romfs_open(&g_rom, &g_cs, &cid, &g_keys, why))) return false;
        g_rom_tid = t->tid;
    }
    u64 sz;
    if (R_FAILED(romfs_read(&g_rom, strstr(t->path, "/romfs/") + 6, data, &sz))) { *why = "system file not found"; return false; }
    *n = sz;
    return true;
}

// ---- drawing ----
static void header(const char *title, const char *sub) {
    ui_text(80, 118, 52, TEXT, title);
    if (sub) ui_text(82, 160, 24, DIM, sub);
}

static void hints(const char *s) { ui_text(80, 682, 22, DIM, s); }

static void button(int i, int sel, int y, const char *label) {
    int x = 80, w = 540, h = 74;
    ui_rect(x, y, w, h, 16, i == sel ? CARD_HI : CARD);
    if (i == sel) ui_frame(x - 4, y - 4, w + 8, h + 8, 20, 4, ACCENT);
    ui_text(x + 30, y + 48, 28, TEXT, label);
}

static void paragraph(int x, int y, int size, Color c, const char *s) {   // '\n' separated lines
    char line[200];
    while (*s) {
        const char *e = strchr(s, '\n');
        size_t n = e ? (size_t)(e - s) : strlen(s);
        snprintf(line, sizeof line, "%.*s", (int)n, s);
        ui_text(x, y, size, c, line);
        y += size * 3 / 2;
        s += n + (e != NULL);
    }
}

static const char *MAIN_ITEMS[] = {"Install basic version", "Restore a backup", "Remove 2on1", "Exit"};
static const char *MAIN_HELP[] = {
    "Builds 2on1 UI (basic version) from\nthis console's own system files and\ninstalls it. Your current theme files\nare backed up first.",
    "Puts back the files saved before an\ninstall or removal.",
    "Removes every 2on1 file so HOME looks\nstock again. The files are backed up\nfirst.",
    "Back to the homebrew menu."};

static void draw(void) {
    ui_begin();
    switch (g_screen) {
    case S_MAIN:
        header("2on1 UI", "Installer \xc2\xb7 basic version");
        ui_rect(80, 196, 1120, 84, 16, CARD);
        ui_text(110, 247, 24, g_fw_ok ? TEXT : WARN, g_fw);
        ui_text(470, 247, 24, TEXT, g_status);
        for (int i = 0; i < 4; i++) button(i, g_sel, 316 + i * 90, MAIN_ITEMS[i]);
        paragraph(680, 360, 24, DIM, MAIN_HELP[g_sel]);
        hints("\xee\x83\xa0 Select      \xee\x83\xa1 Back      \xee\x83\xaf Exit");
        break;
    case S_CONFIRM_INSTALL:
    case S_CONFIRM_REMOVE:
    case S_CONFIRM_RESTORE:
    case S_CONFIRM_DELETE:
        header(g_screen == S_CONFIRM_INSTALL ? "Install basic version" : g_screen == S_CONFIRM_REMOVE ? "Remove 2on1" :
               g_screen == S_CONFIRM_DELETE ? "Delete a backup" : "Restore a backup", NULL);
        paragraph(80, 230, 28, TEXT, g_message);
        button(0, g_sel, 470, "Continue");
        button(1, g_sel, 560, "Back");
        hints("\xee\x83\xa0 Select      \xee\x83\xa1 Back");
        break;
    case S_BACKUPS:
        header("Restore a backup", g_nbackups ? "Newest first" : NULL);
        if (!g_nbackups) paragraph(80, 260, 28, DIM, "No backups yet.\nAn install or removal makes one.");
        for (int i = 0; i < g_nbackups && i < 5; i++) {
            int k = g_backup_sel < 5 ? i : g_backup_sel - 4 + i;
            button(k, g_backup_sel, 200 + i * 90, g_backups[k]);
        }
        hints(g_nbackups ? "\xee\x83\xa0 Restore      \xee\x83\xa2 Delete      \xee\x83\xa1 Back" : "\xee\x83\xa1 Back");
        break;
    case S_RESTART:
        header("Done", NULL);
        paragraph(80, 230, 28, TEXT, g_message);
        button(0, 0, 470, "Restart now");
        hints("\xee\x83\xa0 Restart");
        break;
    case S_ERROR:
        header("Something went wrong", NULL);
        paragraph(80, 230, 28, BAD, g_message);
        button(0, 0, 470, "Back");
        hints("\xee\x83\xa0 Back");
        break;
    }
    ui_end();
}

static void progress(void *ctx, int done, int total, const char *what) {
    const char *title = ctx;
    ui_begin();
    header(title, NULL);
    ui_rect(80, 330, 1120, 18, 9, CARD);
    if (total > 0 && done > 0) ui_rect(80, 330, 1120 * done / total, 18, 9, ACCENT);
    ui_text(80, 400, 24, DIM, what);
    ui_text(80, 682, 22, DIM, "Please wait. Do not turn the console off.");
    ui_end();
}

static void refresh_state(void) {
    Env e = {"sdmc:"};
    g_state = install_state(&e, &g_pack);
    snprintf(g_status, sizeof g_status, "%s", g_state == STATE_BASIC ? "Installed: 2on1 basic version" :
             g_state == STATE_OTHER ? "Installed: another 2on1 version" : "Installed: nothing (stock)");
    g_nbackups = list_backups(&e, g_backups, 16);
}

static void stamp(char *out) {
    time_t t = time(NULL);
    struct tm *tm = localtime(&t);
    strftime(out, 32, "%Y%m%d-%H%M%S", tm);
}

static void run(int what) {                     // 0 install, 1 remove, 2 restore
    static const char *titles[] = {"Installing", "Removing 2on1", "Restoring"};
    char st[32];
    stamp(st);
    Env e = {"sdmc:", sha1_fn, read_stock, NULL, progress, (void *)titles[what], st};
    const char *why = "";
    bool ok = what == 0 ? install_basic(&e, &g_pack, &why) : what == 1 ? uninstall_all(&e, &g_pack, &why)
                        : restore_backup(&e, &g_pack, g_backups[g_backup_sel], &why);
    if (ok) {
        snprintf(g_message, sizeof g_message, "%s\n\nThe console must restart so HOME loads the new files.\nBackup of the previous files: sdmc:/2on1/backups/%s",
                 what == 0 ? "2on1 UI (basic version) is installed." : what == 1 ? "2on1 has been removed." : "The backup has been restored.",
                 what == 2 ? g_backups[g_backup_sel] : st);
        g_screen = S_RESTART;
    } else {
        snprintf(g_message, sizeof g_message, "%s", why);
        g_screen = S_ERROR;
    }
}

static bool prepare(char *err, size_t n) {
    u32 v = hosversionGet();
    snprintf(g_fw, sizeof g_fw, "Firmware %u.%u.%u", HOSVER_MAJOR(v), HOSVER_MINOR(v), HOSVER_MICRO(v));
    g_fw_ok = HOSVER_MAJOR(v) == 23 && HOSVER_MINOR(v) == 5;
    if (!g_fw_ok) strncat(g_fw, " (untested)", sizeof g_fw - strlen(g_fw) - 1);
    FILE *f = fopen("romfs:/basic.pack", "rb");
    if (!f) { snprintf(err, n, "The data pack is missing from this app."); return false; }
    fseek(f, 0, SEEK_END); size_t pn = ftell(f); fseek(f, 0, SEEK_SET);
    g_pack_data = malloc(pn);
    bool rd = g_pack_data && fread(g_pack_data, 1, pn, f) == pn;
    fclose(f);
    if (!rd || !pack_parse(&g_pack, g_pack_data, pn)) { snprintf(err, n, "The data pack is damaged."); return false; }
    if (R_FAILED(ncmInitialize()) || R_FAILED(ncmOpenContentMetaDatabase(&g_db, NcmStorageId_BuiltInSystem)) ||
        R_FAILED(ncmOpenContentStorage(&g_cs, NcmStorageId_BuiltInSystem))) { snprintf(err, n, "Cannot open the system storage."); return false; }
    progress((void *)"Preparing", 0, 0, "Reading the system keys...");
    char dlog[1024] = "";
    if (!keys_derive(&g_keys, dlog, sizeof dlog)) {
        // fall back to a Lockpick_RCM key file
        if (!keys_from_file(&g_keys, "sdmc:/switch/prod.keys")) {
            snprintf(err, n, "Could not read this console's keys.\nRun Lockpick_RCM once, then start this app again.");
            return false;
        }
    }
    refresh_state();
    return true;
}

typedef struct { int x, y, w, h; } Rect;
static bool hit(const Rect *r, int x, int y) { return x >= r->x && x < r->x + r->w && y >= r->y && y < r->y + r->h; }

int main(int argc, char *argv[]) {
    romfsInit();
    padConfigureInput(1, HidNpadStyleSet_NpadStandard);
    PadState pad;
    padInitializeDefault(&pad);
    hidInitializeTouchScreen();
    if (!ui_init()) { romfsExit(); return 1; }
    char err[256];
    if (!prepare(err, sizeof err)) { snprintf(g_message, sizeof g_message, "%s", err); g_screen = S_ERROR; }
    bool fatal = g_screen == S_ERROR, dirty = true, touching = false;
    int tx = 0, ty = 0;
    while (appletMainLoop()) {
        padUpdate(&pad);
        u64 k = padGetButtonsDown(&pad);
        HidTouchScreenState ts = {0};
        bool tap = false;
        if (hidGetTouchScreenStates(&ts, 1)) {
            if (ts.count) { touching = true; tx = ts.touches[0].x; ty = ts.touches[0].y; }
            else if (touching) { touching = false; tap = true; }
        }
        int n = g_screen == S_MAIN ? 4 : g_screen == S_BACKUPS ? g_nbackups : (g_screen == S_RESTART || g_screen == S_ERROR) ? 1 : 2;
        int *sel = g_screen == S_BACKUPS ? &g_backup_sel : &g_sel;
        if (tap) {                                          // buttons: x 80..620
            int base = g_screen == S_MAIN ? 316 : g_screen == S_BACKUPS ? 200 : 470;
            for (int i = 0; i < n && i < 5; i++) {
                Rect r = {80, base + i * 90, 540, 74};
                if (hit(&r, tx, ty)) { *sel = g_screen == S_BACKUPS && g_backup_sel >= 5 ? g_backup_sel - 4 + i : i; k |= HidNpadButton_A; }
            }
        }
        if (k & (HidNpadButton_Down | HidNpadButton_StickLDown)) { if (*sel + 1 < n) (*sel)++; dirty = true; }
        if (k & (HidNpadButton_Up | HidNpadButton_StickLUp)) { if (*sel > 0) (*sel)--; dirty = true; }
        if ((k & HidNpadButton_Plus) && g_screen != S_RESTART) break;
        if (k & HidNpadButton_B) {
            if (g_screen == S_MAIN) break;
            if (g_screen != S_RESTART && !fatal) { g_screen = (g_screen == S_CONFIRM_RESTORE || g_screen == S_CONFIRM_DELETE) ? S_BACKUPS : S_MAIN; g_sel = 0; dirty = true; }
            else if (fatal) break;
        }
        if ((k & HidNpadButton_X) && g_screen == S_BACKUPS && g_nbackups) {
            snprintf(g_message, sizeof g_message, "Backup %s is deleted from the SD card.\nThe files now installed are not changed.", g_backups[g_backup_sel]);
            g_screen = S_CONFIRM_DELETE; g_sel = 1; dirty = true;
            k &= ~(u64)HidNpadButton_A;
        }
        if (k & HidNpadButton_A) {
            dirty = true;
            switch (g_screen) {
            case S_MAIN:
                if (g_sel == 0) {
                    snprintf(g_message, sizeof g_message, "2on1 UI (basic version) will be built from this console's\nsystem files and installed into atmosphere/contents.\n\n%s\nThe console restarts afterwards.",
                             g_state == STATE_NONE ? "No theme files are installed now." : "The current 2on1 files are backed up and replaced.");
                    g_screen = S_CONFIRM_INSTALL; g_sel = 1;
                } else if (g_sel == 1) { refresh_state(); g_backup_sel = 0; g_screen = S_BACKUPS; }
                else if (g_sel == 2) {
                    snprintf(g_message, sizeof g_message, "Every 2on1 file in atmosphere/contents is removed\n(they are backed up first), so HOME looks stock.\nThe console restarts afterwards.");
                    g_screen = S_CONFIRM_REMOVE; g_sel = 1;
                } else goto out;
                break;
            case S_CONFIRM_DELETE:
                if (g_sel == 0) {
                    Env e = {"sdmc:"};
                    const char *why = NULL;
                    if (!delete_backup(&e, g_backups[g_backup_sel], &why)) {
                        snprintf(g_message, sizeof g_message, "Could not delete the backup:\n%s", why);
                        g_screen = S_ERROR; break;
                    }
                    refresh_state();
                    if (g_backup_sel >= g_nbackups) g_backup_sel = g_nbackups ? g_nbackups - 1 : 0;
                }
                g_screen = S_BACKUPS; g_sel = 0;
                break;
            case S_CONFIRM_INSTALL: case S_CONFIRM_REMOVE: case S_CONFIRM_RESTORE:
                if (g_sel == 0) run(g_screen == S_CONFIRM_INSTALL ? 0 : g_screen == S_CONFIRM_REMOVE ? 1 : 2);
                else { g_screen = g_screen == S_CONFIRM_RESTORE ? S_BACKUPS : S_MAIN; g_sel = 0; }
                break;
            case S_BACKUPS:
                if (g_nbackups) {
                    snprintf(g_message, sizeof g_message, "The 2on1 files now installed are removed and the files\nof backup %s are put back.\nThe console restarts afterwards.", g_backups[g_backup_sel]);
                    g_screen = S_CONFIRM_RESTORE; g_sel = 1;
                }
                break;
            case S_RESTART:
                if (R_SUCCEEDED(spsmInitialize())) spsmShutdown(true);
                break;
            case S_ERROR:
                if (fatal) goto out;
                g_screen = S_MAIN; g_sel = 0; refresh_state();
                break;
            }
        }
        if (dirty) { draw(); dirty = false; }
        else svcSleepThread(16000000);
    }
out:
    if (g_rom_tid) romfs_close(&g_rom);
    if (g_keys.spl) splCryptoExit();
    ncmContentStorageClose(&g_cs);
    ncmContentMetaDatabaseClose(&g_db);
    ncmExit();
    pack_free(&g_pack);
    free(g_pack_data);
    ui_exit();
    romfsExit();
    return 0;
}
