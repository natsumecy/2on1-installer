// Decode named sounds from a qlaunch.bfsar; prints name rate frames and writes raw s16 for comparison.
// usage: host_sound <bfsar> <out dir> <name>...
#include <stdio.h>
#include <stdlib.h>
#include "../source/core/sound.h"

int main(int argc, char **argv) {
    FILE *f = fopen(argv[1], "rb"); if (!f) return 2;
    fseek(f, 0, SEEK_END); size_t n = ftell(f); fseek(f, 0, SEEK_SET);
    uint8_t *d = malloc(n); fread(d, 1, n, f); fclose(f);
    int bad = 0;
    for (int i = 3; i < argc; i++) {
        int16_t *p; uint32_t rate; size_t fr;
        if (!snd_decode_native(d, n, argv[i], &p, &rate, &fr)) { printf("%s FAILED\n", argv[i]); bad++; continue; }
        char path[512]; snprintf(path, sizeof path, "%s/%s.raw", argv[2], argv[i]);
        FILE *o = fopen(path, "wb"); fwrite(p, 2, fr, o); fclose(o);
        printf("%s %u %zu\n", argv[i], rate, fr);
        free(p);
        int16_t *q; size_t f48;
        if (!snd_decode48(d, n, argv[i], &q, &f48)) { printf("%s 48k FAILED\n", argv[i]); bad++; } else free(q);
    }
    return bad;
}
