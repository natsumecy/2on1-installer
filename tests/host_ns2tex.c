// usage: host_ns2tex <blarc.zs> <out dir> name...  -> <out>/<name>.rgba (raw RGBA8) + size line
#include <stdio.h>
#include <stdlib.h>
#include "../source/core/ns2.h"
#include "../source/core/ns2tex.h"

int main(int argc, char **argv) {
    FILE *f = fopen(argv[1], "rb"); fseek(f, 0, SEEK_END); size_t n = ftell(f); fseek(f, 0, SEEK_SET);
    uint8_t *raw = malloc(n); fread(raw, 1, n, f); fclose(f);
    uint8_t *d; size_t dn, bn;
    if (!ns2_unzstd(raw, n, &d, &dn)) { puts("unzstd"); return 1; }
    const uint8_t *b = ns2_member(d, dn, "__Combined.bntx", &bn);
    if (!b) { puts("no bntx"); return 1; }
    for (int i = 3; i < argc; i++) {
        uint8_t *px; uint32_t w, h; char p[512];
        if (!ns2tex_rgba(b, bn, argv[i], &px, &w, &h)) { printf("FAIL %s\n", argv[i]); continue; }
        snprintf(p, sizeof p, "%s/%s.rgba", argv[2], argv[i]);
        FILE *o = fopen(p, "wb"); fwrite(px, 1, (size_t)w * h * 4, o); fclose(o);
        printf("%s %u %u\n", argv[i], w, h);
        free(px);
    }
    return 0;
}
