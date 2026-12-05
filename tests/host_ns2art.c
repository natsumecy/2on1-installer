// Dumps everything ns2art computes, as raw files in <out>: icon<i>.raw (56x64), the atlas cells and
// pictures; compared with 2on1-ui by tests/ns2art_check.py.
#include <stdio.h>
#include <stdlib.h>
#include "../source/core/ns2.h"
#include "../source/core/ns2art.h"
static uint8_t *slurp(const char *p, size_t *n) {
    FILE *f = fopen(p, "rb"); if (!f) return NULL;
    fseek(f, 0, SEEK_END); *n = ftell(f); fseek(f, 0, SEEK_SET);
    uint8_t *d = malloc(*n); if (fread(d, 1, *n, f) != *n) return NULL; fclose(f); return d;
}
static void put(const char *dir, const char *name, const void *d, size_t n) {
    char p[512]; snprintf(p, sizeof p, "%s/%s", dir, name);
    FILE *f = fopen(p, "wb"); fwrite(d, 1, n, f); fclose(f);
}
int main(int argc, char **argv) {
    if (argc != 3) { fprintf(stderr, "usage: host_ns2art <layout .blarc.zs> <outdir>\n"); return 2; }
    size_t zn, n, bn; uint8_t *z = slurp(argv[1], &zn), *d;
    if (!z || !ns2_unzstd(z, zn, &d, &n)) return 1;
    const uint8_t *b = ns2_member(d, n, "__Combined.bntx", &bn);
    if (!b) return 1;
    uint8_t icon[56 * 64]; char nm[64];
    for (int i = 0; i < 7; i++) { if (!ns2art_icon_alpha(b, bn, i, icon)) return 3; snprintf(nm, sizeof nm, "icon%d.raw", i); put(argv[2], nm, icon, sizeof icon); }
    Ns2Art *a = malloc(sizeof *a); const char *why = "";
    if (!ns2art_make(a, b, bn, &why)) { fprintf(stderr, "ns2art: %s\n", why); return 4; }
    put(argv[2], "ctrl0.raw", a->ctrl0, sizeof a->ctrl0); put(argv[2], "pvr0.raw", a->pvr0, sizeof a->pvr0);
    put(argv[2], "news0.raw", a->news0, sizeof a->news0); put(argv[2], "newsfin.raw", a->news_fin, sizeof a->news_fin);
    put(argv[2], "vgc.raw", a->vgc, sizeof a->vgc); put(argv[2], "pwr.raw", a->pwr, sizeof a->pwr);
    put(argv[2], "shop.raw", a->shop, sizeof a->shop); put(argv[2], "splay.raw", a->splay, sizeof a->splay);
    put(argv[2], "nso.raw", a->nso, sizeof a->nso); put(argv[2], "hdr_set.raw", a->hdr_set, 4096);
    put(argv[2], "hdr_ctrl.raw", a->hdr_ctrl, 4096); put(argv[2], "hdr_album.raw", a->hdr_album, 4096);
    put(argv[2], "ntf.raw", a->ntf, sizeof a->ntf);
    printf("ok\n");
    return 0;
}
