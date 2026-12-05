// Host test of install / restore / uninstall on a fake SD root.
// usage: host_install <pack> <stock-romfs> <root>   (root prepared by test_install.sh)
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <CommonCrypto/CommonDigest.h>
#include "../source/core/install.h"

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

int main(int argc, char **argv) {
    uint8_t *pd; size_t pn;
    Pack p;
    if (!slurp(argv[1], &pd, &pn) || !pack_parse(&p, pd, pn)) { puts("bad pack"); return 2; }
    g_stock = argv[2];
    Env e = {argv[3], sha1, reader, NULL, NULL, NULL, "20261205-000001"};
    const char *why = "";
    const char *step = argv[4];
    printf("state before: %d\n", install_state(&e, &p));
    bool ok = false;
    if (!strcmp(step, "install")) ok = install_basic(&e, &p, &why);
    else if (!strcmp(step, "restore")) ok = restore_backup(&e, &p, argv[5], &why);
    else if (!strcmp(step, "delete")) ok = delete_backup(&e, argv[5], &why);
    else if (!strcmp(step, "uninstall")) { e.stamp = "20261205-000002"; ok = uninstall_all(&e, &p, &why); }
    printf("%s %s %s\nstate after: %d\n", step, ok ? "ok" : "FAILED", ok ? "" : why, install_state(&e, &p));
    return !ok;
}
