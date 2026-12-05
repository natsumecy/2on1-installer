// usage: host_parts <pack>  -> the part of every managed path; fails if one has none
#include <stdio.h>
#include <stdlib.h>
#include "../source/core/pack.h"
#include "../source/core/parts.h"

int main(int argc, char **argv) {
    FILE *f = fopen(argv[1], "rb"); fseek(f, 0, SEEK_END); size_t n = ftell(f); fseek(f, 0, SEEK_SET);
    uint8_t *d = malloc(n); fread(d, 1, n, f); fclose(f);
    Pack p;
    if (!pack_parse(&p, d, n)) { puts("bad pack"); return 1; }
    int count[PART_COUNT] = {0}, bad = 0, targets[PART_COUNT] = {0};
    for (uint32_t i = 0; i < p.nmanaged; i++) {
        int k = part_of(p.managed[i]);
        if (k < 0) { printf("NO PART: %s\n", p.managed[i]); bad++; } else count[k]++;
    }
    for (uint32_t i = 0; i < p.count; i++) { int k = part_of(p.t[i].path); if (k < 0) bad++; else targets[k]++; }
    for (int k = 0; k < PART_COUNT; k++) printf("part %2d: %2d managed, %2d in pack\n", k, count[k], targets[k]);
    printf("%s\n", bad ? "FAIL" : "ok");
    return bad != 0;
}
