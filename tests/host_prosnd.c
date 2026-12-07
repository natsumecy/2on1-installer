// usage: host_prosnd <stock romfs root> <folder with the successor .zs files> <out dir>
// Writes qlaunch.bfsar, myPage.bfsar, netConnect.bfsar and the overlay <name>.raw files as 2on1 UI Pro makes them.
#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#include "../source/core/ns2.h"
#include "../source/core/prosnd.h"

static uint8_t *slurp(const char *p, size_t *n) {
    FILE *f = fopen(p, "rb");
    if (!f) { fprintf(stderr, "cannot read %s\n", p); exit(1); }
    fseek(f, 0, SEEK_END); *n = ftell(f); fseek(f, 0, SEEK_SET);
    uint8_t *d = malloc(*n); fread(d, 1, *n, f); fclose(f);
    return d;
}

static uint8_t *bars(const char *dir, int which, size_t *n) {
    char p[512]; size_t rn; uint8_t *d;
    snprintf(p, sizeof p, "%s/%s", dir, NS2_FILE_NAMES[which]);
    uint8_t *raw = slurp(p, &rn);
    if (!ns2_unzstd(raw, rn, &d, n)) { fprintf(stderr, "cannot decompress %s\n", p); exit(1); }
    free(raw);
    return d;
}

static void put(const char *dir, const char *name, const uint8_t *d, size_t n) {
    char p[512]; snprintf(p, sizeof p, "%s/%s", dir, name);
    FILE *f = fopen(p, "wb"); fwrite(d, 1, n, f); fclose(f);
}

int main(int argc, char **argv) {
    if (argc < 4) { puts("usage: host_prosnd <stock romfs> <ns2 dir> <out>"); return 2; }
    size_t sn, on, n; char p[512]; const char *why; uint8_t *out;
    uint8_t *sys = bars(argv[2], NS2_SYS_SND, &sn), *ovl = bars(argv[2], NS2_OVL_SND, &on);
    clock_t t = clock();
    snprintf(p, sizeof p, "%s/0100000000001000/romfs/sound/qlaunch.bfsar", argv[1]);
    uint8_t *st = slurp(p, &n);
    if (!prosnd_qlaunch(st, n, sys, sn, &out, &why)) { printf("qlaunch: %s\n", why); return 1; }
    put(argv[3], "qlaunch.bfsar", out, n); free(out); free(st);
    printf("qlaunch %.2fs\n", (double)(clock() - t) / CLOCKS_PER_SEC);
    snprintf(p, sizeof p, "%s/0100000000001013/romfs/sound/myPage.bfsar", argv[1]);
    st = slurp(p, &n);
    if (!prosnd_mypage(st, n, sys, sn, &out, &why)) { printf("myPage: %s\n", why); return 1; }
    put(argv[3], "myPage.bfsar", out, n); free(out); free(st);
    snprintf(p, sizeof p, "%s/0100000000001006/romfs/sound/netConnect.bfsar", argv[1]);
    st = slurp(p, &n);
    if (!prosnd_netconnect(st, n, sys, sn, &out, &why)) { printf("netConnect: %s\n", why); return 1; }
    put(argv[3], "netConnect.bfsar", out, n); free(out); free(st);
    for (int i = 0; i < prosnd_overlay_count(); i++) {
        size_t rn;
        snprintf(p, sizeof p, "%s/010000000000100C/romfs/sound/%s.raw", argv[1], prosnd_overlay_name(i));
        st = slurp(p, &n);
        if (!prosnd_overlay(i, st, n, ovl, on, &out, &rn, &why)) { printf("%s: %s\n", prosnd_overlay_name(i), why); return 1; }
        snprintf(p, sizeof p, "%s.raw", prosnd_overlay_name(i));
        put(argv[3], p, out, rn); free(out); free(st);
    }
    printf("done %.2fs\n", (double)(clock() - t) / CLOCKS_PER_SEC);
    return 0;
}
