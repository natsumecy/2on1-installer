// Render every installer screen to PNG on a PC (the console uses its shared system font; pass any
// TrueType font here). usage: host_ui <font.ttf/ttc> <out dir>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <zlib.h>
#include "../source/screens.h"
#include "../source/ui.h"
#include "../source/i18n.h"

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

static char m_cf[1024], m_cf2[1024], m_done[512], m_del[512], m_rst[1024], ns2t[1024];

int main(int argc, char **argv) {
    void *font = slurp(argv[1]), *zh = argc > 3 ? slurp(argv[3]) : NULL;
    if (!font || !ui_font(font, NULL)) { puts("font?"); return 1; }
    if (zh) ui_font_zh(zh);
    if (i18n_missing()) { printf("%d texts missing\n", i18n_missing()); return 1; }
    ui_target(px, UI_W);
    static const char backups[3][32] = {"20261205-031544", "20261205-020207", "20261204-231010"};
    static const char backup_fw[3][16] = {"23.5.0", "23.1.0", ""};
    static Ns2Report ok, bad;
    for (int f = 0; f < NS2_NFILES; f++) ok.state[f] = NS2_OK;
    bad = ok;
    bad.state[NS2_LAYOUT] = NS2_ABSENT; snprintf(bad.detail[NS2_LAYOUT], 96, "Not found");
    bad.state[NS2_OVL_SND] = NS2_INCOMPLETE; bad.missing[NS2_OVL_SND] = 12;
    static const char *const DIR[LANG_COUNT] = {"", "/zh", "/ja", "/de", "/fr"};
    for (int lang = 0; lang < LANG_COUNT; lang++) {
    i18n_set((Lang)lang);
    ui_font_zh_first(lang == LANG_ZH);
    View base = {.screen = S_MAIN, .fw = "23.5.0", .fw_ok = true, .state = STATE_SHOWN_OTHER,
                 .nbackups = 3, .backups = backups, .backup_fw = backup_fw, .frame = 70, .lang_system = lang};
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
        {"M2-language", base},
        {"S1-splash", base},
        {"S2-disclaimer", base},
        {"S3-disclaimer-light", base},
        {"F1-folder-moved", base},
        {"F2-folder-moved-part", base},
    };
    for (int i = 12; i < 18; i++) {
        shots[i].v.screen = S_PARTS; shots[i].v.parts = PARTS_LAYOUT & ~PART_BIT(PART_ALBUM) & ~PART_BIT(PART_KEYBOARD);
        shots[i].v.psel = 1; shots[i].v.frame = 120;
    }
    char build[512];
    shots[13].v.pro = shots[13].v.pro_ok = true; shots[13].v.ns2 = &ok; shots[13].v.psel = 12;
    shots[13].v.parts |= PART_BIT(PART_ICONS) | PART_BIT(PART_SND_HOME) | PART_BIT(PART_SND_OVERLAY);
    shots[14].v.pro = true; shots[14].v.ns2 = &bad; shots[14].v.psel = 12;
    shots[15].v.psel = 12;
    shots[16].v.screen = S_CONFIRM_INSTALL; shots[16].v.dsel = 1; shots[16].v.psel = 12;
    snprintf(build, sizeof build, tr(T_CF_BUILD), tr(T_CF_ALL), tr(T_CF_WITH_LOOK_SOUNDS));
    snprintf(m_cf2, sizeof m_cf2, "%s\n\n%s\n\n%s", build, tr(T_CF_BASIC), tr(T_CF_RESTARTS));
    shots[16].v.message = m_cf2;
    shots[17].v.light = true; shots[17].v.pro = shots[17].v.pro_ok = true; shots[17].v.ns2 = &ok; shots[17].v.psel = 14;
    shots[1].v.sel = MAIN_RESTORE; shots[1].v.frame = 200;
    shots[2].v.screen = S_CONFIRM_INSTALL; shots[2].v.dsel = 1;
    snprintf(build, sizeof build, tr(T_CF_BUILD), tr(T_CF_ALL), "");
    snprintf(m_cf, sizeof m_cf, "%s\n\n%s\n\n%s", build, tr(T_CF_OTHER), tr(T_CF_RESTARTS));
    shots[2].v.message = m_cf;
    shots[3].v.screen = S_PROGRESS; shots[3].v.ptitle = tr(T_PR_INSTALLING); shots[3].v.pwhat = "0100000000001000/romfs/lyt/Set.szs";
    shots[3].v.pdone = 31; shots[3].v.ptotal = 53;
    shots[4].v.screen = S_RESTART;
    char bk[160];
    snprintf(bk, sizeof bk, tr(T_DONE_BACKUP), "20261205-131645");
    snprintf(m_done, sizeof m_done, "%s\n%s%s", tr(T_DONE_INSTALL), tr(T_DONE_RESTART), bk);
    shots[4].v.message = m_done;
    shots[5].v.screen = S_BACKUPS; shots[5].v.backup_sel = 1; shots[5].v.frame = 300;
    shots[6].v.screen = S_CONFIRM_DELETE; shots[6].v.backup_sel = 1;
    snprintf(m_del, sizeof m_del, tr(T_CF_DELETE), "2026-12-05  02:02:07");
    shots[6].v.message = m_del;
    shots[7].v.screen = S_ERROR; shots[7].v.message = tr(T_ERR_KEYS);
    shots[8].v.screen = S_ABOUT; shots[8].v.message = tr(T_ABOUT);
    shots[9].v.light = true;
    shots[10].v = shots[2].v; shots[10].v.light = true;
    shots[11].v = shots[3].v; shots[11].v.light = true;
    shots[18].v.screen = S_BACKUPS; shots[18].v.backup_sel = 0;
    shots[19].v.screen = S_BACKUPS; shots[19].v.backup_sel = 2;
    shots[20].v.screen = S_CONFIRM_RESTORE; shots[20].v.backup_sel = 1;
    char warn[320];
    snprintf(warn, sizeof warn, tr(T_CF_RESTORE_OTHER), "23.1.0", "23.5.0");
    snprintf(m_rst, sizeof m_rst, tr(T_CF_RESTORE), "2026-12-05  02:02:07", warn);
    shots[20].v.message = m_rst;
    shots[21].v = shots[14].v; screens_ns2_text(&shots[21].v, ns2t, sizeof ns2t);
    shots[21].v.screen = S_INFO; shots[21].v.message = ns2t;
    shots[22].v.screen = S_LANG; shots[22].v.lsel = 2; shots[22].v.lang_choice = 0;
    shots[23].v.screen = S_PROGRESS; shots[23].v.splash = true; shots[23].v.pwhat = tr(T_PR_KEYS);
    shots[24].v.screen = S_DISCLAIMER; shots[24].v.splash = true; shots[24].v.dsel = 1; shots[24].v.message = tr(T_DISCLAIMER);
    shots[25].v = shots[24].v; shots[25].v.light = true;
    shots[26].v.screen = S_ABOUT; shots[26].v.message = tr(T_MOVED);
    shots[27].v.screen = S_ABOUT; shots[27].v.message = tr(T_MOVED_PART);
    char path[512];
    snprintf(path, sizeof path, "mkdir -p '%s%s'", argv[2], DIR[lang]);
    if (system(path)) return 1;
    for (size_t i = 0; i < sizeof shots / sizeof *shots; i++) {
        screens_draw(&shots[i].v);
        snprintf(path, sizeof path, "%s%s/%s.png", argv[2], DIR[lang], shots[i].name);
        png(path);
    }
    }
    puts("ok");
    return 0;
}
