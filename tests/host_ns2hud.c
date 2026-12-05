// host_ns2hud <font .bfarc.zs> <outdir>: frame<d>.raw (480x720) with 2on1-ui's places, for
// tests/ns2hud_check.py.
#include <stdio.h>
#include <stdlib.h>
#include "../source/core/ns2.h"
#include "../source/core/ns2hud.h"
static const int PLACE[10][2] = {{-22, 81}, {-3, 78}, {-18, 78}, {-27, 77}, {-10, 78}, {-22, 70}, {-23, 70}, {-40, 70}, {-24, 82}, {-18, 85}};
int main(int argc, char **argv) {
    if (argc != 3) return 2;
    FILE *f = fopen(argv[1], "rb"); if (!f) return 1;
    fseek(f, 0, SEEK_END); size_t zn = ftell(f); fseek(f, 0, SEEK_SET);
    uint8_t *z = malloc(zn), *d, *ttf; size_t n, tn;
    if (fread(z, 1, zn, f) != zn) return 1;
    if (!ns2_unzstd(z, zn, &d, &n) || !ns2_font_ttf(d, n, &ttf, &tn)) return 3;
    Ns2Hud *h = ns2hud_open(ttf, tn);
    if (!h) { puts("open failed"); return 4; }
    static uint8_t fr[480 * 720];
    for (int k = 0; k < 10; k++) {
        if (!ns2hud_frame(h, k, PLACE[k][0], PLACE[k][1], fr)) { puts("frame failed"); return 5; }
        char p[512]; snprintf(p, sizeof p, "%s/frame%d.raw", argv[2], k);
        FILE *o = fopen(p, "wb"); fwrite(fr, 1, sizeof fr, o); fclose(o);
    }
    ns2hud_close(h);
    puts("ok");
    return 0;
}
