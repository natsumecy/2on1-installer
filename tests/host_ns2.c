// usage: host_ns2 <folder> [font-out.ttf]  -> prints the Pro input report (exit 0 = all OK)
#include <stdio.h>
#include <stdlib.h>
#include "../source/core/ns2.h"

static const char *ST[] = {"absent", "bad", "incomplete", "ok"};

int main(int argc, char **argv) {
    Ns2Report r;
    bool ok = ns2_check(argv[1], &r);
    for (int f = 0; f < NS2_NFILES; f++)
        printf("  %-46s %-10s missing %-3d %s\n", NS2_FILE_NAMES[f], ST[r.state[f]], r.missing[f], r.detail[f]);
    if (argc > 2 && r.state[NS2_FONT] == NS2_OK) {
        char p[512]; snprintf(p, sizeof p, "%s/%s", argv[1], NS2_FILE_NAMES[NS2_FONT]);
        FILE *f = fopen(p, "rb"); fseek(f, 0, SEEK_END); size_t n = ftell(f); fseek(f, 0, SEEK_SET);
        uint8_t *raw = malloc(n); fread(raw, 1, n, f); fclose(f);
        uint8_t *d, *ttf; size_t dn, tn;
        if (ns2_unzstd(raw, n, &d, &dn) && ns2_font_ttf(d, dn, &ttf, &tn)) { FILE *o = fopen(argv[2], "wb"); fwrite(ttf, 1, tn, o); fclose(o); }
    }
    printf("%s\n", ok ? "ALL OK" : "NOT OK");
    return !ok;
}
