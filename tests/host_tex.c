// Host test: every stock-derived texture op against the Python build, byte for byte.
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../source/core/tex.h"
#include "../source/core/texops.h"

static uint8_t *slurp(const char *path, size_t *n) {
    FILE *f = fopen(path, "rb");
    if (!f) return NULL;
    fseek(f, 0, SEEK_END); *n = ftell(f); fseek(f, 0, SEEK_SET);
    uint8_t *b = malloc(*n ? *n : 1);
    if (fread(b, 1, *n, f) != *n) { free(b); b = NULL; }
    fclose(f);
    return b;
}

int main(int argc, char **argv) {
    char path[1024], line[512];
    snprintf(path, sizeof path, "%s/list.txt", argv[1]);
    FILE *l = fopen(path, "r");
    int pass = 0, fail = 0;
    while (l && fgets(line, sizeof line, l)) {
        char aid[256], name[128];
        int op;
        if (sscanf(line, "%255[^\t]\t%127[^\t]\t%d", aid, name, &op) != 3) continue;
        size_t sn, en;
        snprintf(path, sizeof path, "%s/%s/stock.bntx", argv[1], aid);
        uint8_t *s = slurp(path, &sn);
        snprintf(path, sizeof path, "%s/%s/expect.bntx", argv[1], aid);
        uint8_t *e = slurp(path, &en);
        uint8_t *o = malloc(en);
        memcpy(o, e, en);
        Tex t;
        tex_find(o, en, name, &t);
        if (op == TEXOP_VGC_CELL0) {                       // only cell 0 comes from the stock ring
            uint32_t gw = (((t.w + 3) / 4) * 8 + 63) / 64;
            for (uint32_t by = 0; by < 32; by++) for (uint32_t bx = 0; bx < 32; bx++)
                memset(o + t.data + gob_addr(bx * 8, by, gw, t.bh), 0, 8);
        } else memset(o + t.data, 0, t.size);              // the template: texture blanked
        const char *why = "";
        bool ok = texop_apply(op, name, s, sn, o, en, &why);
        size_t diff = 0;
        for (size_t i = 0; i < t.size; i++) diff += o[t.data + i] != e[t.data + i];
        bool same = ok && !diff && !memcmp(o, e, en);
        printf("%s %-28s op %d %s", same ? "ok  " : "FAIL", name, op, aid);
        if (!same) printf("  (%s, %zu of %u bytes differ)", ok ? "result" : why, diff, t.size);
        printf("\n");
        same ? pass++ : fail++;
        free(s); free(e); free(o);
    }
    printf("\npass %d  fail %d\n", pass, fail);
    return fail != 0;
}
