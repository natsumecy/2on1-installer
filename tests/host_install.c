// Host test of install / restore / uninstall on a fake SD root.
// usage: host_install <pack> <stock-romfs> <root>   (root prepared by test_install.sh)
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <dirent.h>
#include <sys/stat.h>
#include <CommonCrypto/CommonDigest.h>
#include "../source/core/install.h"
#include "../source/core/ns2art.h"
#include "../source/core/ns2hud.h"
#include "../source/core/ns2.h"

static void sha1(void *dst, const void *src, size_t n) { CC_SHA1(src, (CC_LONG)n, dst); }
static const char *g_stock;

static bool slurp(const char *path, uint8_t **d, size_t *n) {
    FILE *f = fopen(path, "rb");
    if (!f) return false;
    fseek(f, 0, SEEK_END); *n = ftell(f); fseek(f, 0, SEEK_SET);
    *d = malloc(*n ? *n : 1);
    bool ok = fread(*d, 1, *n, f) == *n;
    fclose(f);
    return ok;
}
static bool reader(void *ctx, const PackTarget *t, uint8_t **d, size_t *n, const char **why) {
    char path[512];
    snprintf(path, sizeof path, "%s/%s", g_stock, t->path);
    if (!slurp(path, d, n)) { *why = "stock missing"; return false; }
    return true;
}

// WHOLE=1: list every stock file of the whole titles (as main.c does from the system NCAs).
static char (*g_list)[160];
static uint32_t g_nlist;
static void walk(const char *dir, const char *rel, Pack *p) {
    DIR *d = opendir(dir);
    if (!d) return;
    struct dirent *de;
    char sub[512], r[512];
    while ((de = readdir(d))) {
        if (de->d_name[0] == '.') continue;
        snprintf(sub, sizeof sub, "%s/%s", dir, de->d_name);
        snprintf(r, sizeof r, "%s/%s", rel, de->d_name);
        struct stat st;
        if (stat(sub, &st)) continue;
        if (S_ISDIR(st.st_mode)) { walk(sub, r, p); continue; }
        g_list = realloc(g_list, (g_nlist + 1) * sizeof *g_list);
        snprintf(g_list[g_nlist++], sizeof g_list[0], "%s", r);
        pack_add_managed(p, r);
    }
    closedir(d);
}
static void list_whole(Pack *p) {
    g_list = calloc(1, sizeof *g_list);
    uint32_t n = p->nmanaged;
    for (uint32_t i = 0; i < n; i++) {
        bool seen = false;
        for (uint32_t k = 0; k < i && !seen; k++) seen = !strncmp(p->managed[k], p->managed[i], 16);
        if (seen || !whole_title(p->managed[i])) continue;
        char dir[512], rel[32];
        snprintf(dir, sizeof dir, "%s/%.16s/romfs", g_stock, p->managed[i]);
        snprintf(rel, sizeof rel, "%.16s/romfs", p->managed[i]);
        walk(dir, rel, p);
    }
}

int main(int argc, char **argv) {
    uint8_t *pd; size_t pn;
    Pack p;
    if (!slurp(argv[1], &pd, &pn) || !pack_parse(&p, pd, pn)) { puts("bad pack"); return 2; }
    g_stock = argv[2];
    if (getenv("WHOLE")) list_whole(&p);
    Env e = {argv[3], sha1, reader, NULL, NULL, NULL, "20261205-000001", true, "23.5.0", g_list, g_nlist};
    const char *why = "";
    const char *step = argv[4];
    printf("state before: %d\n", install_state(&e, &p));
    bool ok = false;
    if (!strcmp(step, "install")) ok = install_basic(&e, &p, &why);
    else if (!strcmp(step, "parts")) {          // parts <hex mask> [folder with the successor .zs files]
        ProInputs snd = {0};
        uint8_t *raw; size_t rn;
        char path[512];
        for (int k = 0; argc > 6 && k < 2; k++) {
            snprintf(path, sizeof path, "%s/%s", argv[6], NS2_FILE_NAMES[k ? NS2_OVL_SND : NS2_SYS_SND]);
            if (!slurp(path, &raw, &rn)) { puts("no successor file"); return 2; }
            if (!ns2_unzstd(raw, rn, k ? (uint8_t **)&snd.ovl : (uint8_t **)&snd.sys, k ? &snd.ovl_n : &snd.sys_n)) return 2;
            free(raw);
        }
        static Ns2Art art;
        snprintf(path, sizeof path, "%s/%s", argc > 6 ? argv[6] : "", NS2_FILE_NAMES[NS2_LAYOUT]);
        if (argc > 6 && slurp(path, &raw, &rn)) {
            uint8_t *lay; size_t ln, bn;
            const uint8_t *b;
            if (ns2_unzstd(raw, rn, &lay, &ln) && (b = ns2_member(lay, ln, "__Combined.bntx", &bn)) && ns2art_make(&art, b, bn, &why))
                snd.art = &art;
            free(raw);
        }
        snprintf(path, sizeof path, "%s/%s", argc > 6 ? argv[6] : "", NS2_FILE_NAMES[NS2_FONT]);
        if (argc > 6 && slurp(path, &raw, &rn)) {
            uint8_t *fa, *ttf; size_t fn, tn;
            if (ns2_unzstd(raw, rn, &fa, &fn) && ns2_font_ttf(fa, fn, &ttf, &tn)) snd.hud = ns2hud_open(ttf, tn);
            free(raw);
        }
        ok = install_parts(&e, &p, (uint32_t)strtoul(argv[5], NULL, 16), argc > 6 ? &snd : NULL, &why);
        printf("installed parts: %x\n", installed_parts(&e));
    }
    else if (!strcmp(step, "restore")) ok = restore_backup(&e, &p, argv[5], &why);
    else if (!strcmp(step, "delete")) ok = delete_backup(&e, argv[5], &why);
    else if (!strcmp(step, "uninstall")) { e.stamp = "20261205-000002"; ok = uninstall_all(&e, &p, &why); }
    printf("%s %s %s\nstate after: %d\n", step, ok ? "ok" : "FAILED", ok ? "" : why, install_state(&e, &p));
    return !ok;
}
