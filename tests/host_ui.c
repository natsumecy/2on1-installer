// Render every installer screen to PNG on a PC (the console uses its shared system font; pass any
// TrueType font here). usage: host_ui <font.ttf/ttc> <out dir>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <zlib.h>
#include "../source/screens.h"
#include "../source/ui.h"

static uint32_t px[UI_W * UI_H];

static void put32(FILE *f, uint32_t v) { unsigned char b[4] = {v >> 24, v >> 16, v >> 8, v}; fwrite(b, 1, 4, f); }
static void chunk(FILE *f, const char *type, const unsigned char *d, uint32_t n) {
    put32(f, n);
    unsigned long c = crc32(0, (const unsigned char *)type, 4);
    fwrite(type, 1, 4, f);
    if (n) { fwrite(d, 1, n, f); c = crc32(c, d, n); }
    put32(f, c);
}
static void png(const char *path) {
    size_t raw_n = (size_t)UI_H * (UI_W * 3 + 1);
    unsigned char *raw = malloc(raw_n), *z = malloc(compressBound(raw_n));
    for (int y = 0; y < UI_H; y++) {
        unsigned char *r = raw + y * (UI_W * 3 + 1);
        *r++ = 0;
        for (int x = 0; x < UI_W; x++) { uint32_t p = px[y * UI_W + x]; *r++ = p; *r++ = p >> 8; *r++ = p >> 16; }
    }
    uLongf zn = compressBound(raw_n);
    compress2(z, &zn, raw, raw_n, 6);
    FILE *f = fopen(path, "wb");
    fwrite("\x89PNG\r\n\x1a\n", 1, 8, f);
    unsigned char ihdr[13] = {0, 0, UI_W >> 8, UI_W & 255, 0, 0, UI_H >> 8, UI_H & 255, 8, 2, 0, 0, 0};
    chunk(f, "IHDR", ihdr, 13);
    chunk(f, "IDAT", z, zn);
    chunk(f, "IEND", NULL, 0);
    fclose(f);
    free(raw); free(z);
}

static void *slurp(const char *p) {
    FILE *f = fopen(p, "rb"); if (!f) return NULL;
    fseek(f, 0, SEEK_END); long n = ftell(f); fseek(f, 0, SEEK_SET);
    void *d = malloc(n); fread(d, 1, n, f); fclose(f); return d;
}

int main(int argc, char **argv) {
    void *font = slurp(argv[1]);
    if (!font || !ui_font(font, NULL)) { puts("font?"); return 1; }
    ui_target(px, UI_W);
    static const char backups[3][32] = {"20261205-031544", "20261205-020207", "20261204-231010"};
    static const char backup_fw[3][16] = {"23.5.0", "23.1.0", ""};
    View base = {.screen = S_MAIN, .fw = "23.5.0", .fw_ok = true, .state = STATE_SHOWN_OTHER,
                 .nbackups = 3, .backups = backups, .backup_fw = backup_fw, .frame = 70};
    struct { const char *name; View v; } shots[] = {
        {"1-main", base},
        {"2-main-restore", base},
        {"3-confirm-install", base},
        {"4-progress", base},
        {"5-restart", base},
        {"6-backups", base},
        {"7-confirm-delete", base},
        {"8-error", base},
        {"9-about", base},
        {"L1-main-light", base},
        {"L2-confirm-light", base},
        {"L3-progress-light", base},
        {"P1-parts", base},
        {"P2-parts-pro", base},
        {"P3-parts-ns2-bad", base},
        {"P4-parts-install", base},
        {"P5-parts-confirm", base},
        {"P6-parts-light", base},
        {"B1-backup-same", base},
        {"B2-backup-unrecorded", base},
        {"B3-restore-other-version", base},
        {"P7-ns2-details", base},
    };
    static Ns2Report ok, bad;
    for (int f = 0; f < NS2_NFILES; f++) ok.state[f] = NS2_OK;
    bad = ok;
    bad.state[NS2_LAYOUT] = NS2_ABSENT; snprintf(bad.detail[NS2_LAYOUT], 96, "Not found");
    bad.state[NS2_OVL_SND] = NS2_INCOMPLETE; bad.missing[NS2_OVL_SND] = 12;
    for (int i = 12; i < 18; i++) {
        shots[i].v.screen = S_PARTS; shots[i].v.parts = PARTS_LAYOUT & ~PART_BIT(PART_ALBUM) & ~PART_BIT(PART_KEYBOARD);
        shots[i].v.psel = 1; shots[i].v.frame = 120;
    }
    shots[13].v.pro = shots[13].v.pro_ok = true; shots[13].v.ns2 = &ok; shots[13].v.psel = 12;
    shots[13].v.parts |= PART_BIT(PART_ICONS) | PART_BIT(PART_SND_HOME) | PART_BIT(PART_SND_OVERLAY);
    shots[14].v.pro = true; shots[14].v.ns2 = &bad; shots[14].v.psel = 12;
    shots[15].v.psel = 12;
    shots[16].v.screen = S_CONFIRM_INSTALL; shots[16].v.dsel = 1; shots[16].v.psel = 12;
    shots[16].v.message = "2on1 UI with the Switch 2 look and sounds will be built from this console's system files and installed.\n\nThe 2on1 files installed now are backed up first.\n\nThe console restarts afterwards.";
    shots[17].v.light = true; shots[17].v.pro = shots[17].v.pro_ok = true; shots[17].v.ns2 = &ok; shots[17].v.psel = 14;
    shots[1].v.sel = MAIN_RESTORE; shots[1].v.frame = 200;
    shots[2].v.screen = S_CONFIRM_INSTALL; shots[2].v.dsel = 1;
    shots[2].v.message = "2on1 UI will be built from this console's system files and installed.\n\nFiles from another tool (or another 2on1 version) are at the paths 2on1 uses. They are replaced and kept in a backup: restore it to get them back. Other files are left alone.\n\nThe console restarts afterwards.";
    shots[3].v.screen = S_PROGRESS; shots[3].v.ptitle = "Installing"; shots[3].v.pwhat = "0100000000001000/romfs/lyt/Set.szs";
    shots[3].v.pdone = 31; shots[3].v.ptotal = 53;
    shots[4].v.screen = S_RESTART;
    shots[4].v.message = "2on1 UI is installed.\nRestart the console so HOME loads the new files.\n\nBackup of the previous files:\nsdmc:/2on1/backups/20261205-131645";
    shots[5].v.screen = S_BACKUPS; shots[5].v.backup_sel = 1; shots[5].v.frame = 300;
    shots[6].v.screen = S_CONFIRM_DELETE; shots[6].v.backup_sel = 1;
    shots[6].v.message = "The backup from 2026-12-05  02:02:07\nis deleted from the SD card.\nThe files installed now are not changed.";
    shots[7].v.screen = S_ERROR; shots[7].v.message = "Could not read this console's keys.\nRun Lockpick_RCM once, then start this app again.";
    shots[8].v.screen = S_ABOUT; shots[8].v.message = SCREENS_ABOUT;
    shots[9].v.light = true;
    shots[10].v = shots[2].v; shots[10].v.light = true;
    shots[11].v = shots[3].v; shots[11].v.light = true;
    shots[18].v.screen = S_BACKUPS; shots[18].v.backup_sel = 0;
    shots[19].v.screen = S_BACKUPS; shots[19].v.backup_sel = 2;
    shots[20].v.screen = S_CONFIRM_RESTORE; shots[20].v.backup_sel = 1;
    shots[20].v.message = "The 2on1 files installed now are replaced by the files of the backup from 2026-12-05  02:02:07.\n\nThis backup was made on system 23.1.0, this console now runs 23.5.0. Files made for another version can stop HOME from starting.\n\nThe console restarts afterwards.";
    static char ns2t[400];
    shots[21].v = shots[14].v; screens_ns2_text(&shots[21].v, ns2t, sizeof ns2t);
    shots[21].v.screen = S_INFO; shots[21].v.message = ns2t;
    char path[512];
    for (size_t i = 0; i < sizeof shots / sizeof *shots; i++) {
        screens_draw(&shots[i].v);
        snprintf(path, sizeof path, "%s/%s.png", argv[2], shots[i].name);
        png(path);
    }
    puts("ok");
    return 0;
}
