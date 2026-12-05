// Host test: rebuild each basic-build archive from the stock .szs with the C pipeline
// (Yaz0 -> SARC -> per-file delta/replacement -> SARC repack -> Yaz0) and compare with the
// Python output byte for byte. Fixtures (console-derived, never committed) come from
// tests/make_fixtures.py.
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../source/core/yaz0.h"
#include "../source/core/sarc.h"
#include "../source/core/delta.h"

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
    const char *dir = argv[1];
    char path[1024], line[1024];
    snprintf(path, sizeof path, "%s/list.txt", dir);
    FILE *list = fopen(path, "r");
    if (!list) { perror(path); return 2; }
    int pass = 0, fail = 0;
    while (fgets(line, sizeof line, list)) {
        line[strcspn(line, "\n")] = 0;
        char *id = line;                                  // archive id: fixture subdirectory
        size_t sn, en;
        snprintf(path, sizeof path, "%s/%s/stock.szs", dir, id);
        uint8_t *stock = slurp(path, &sn);
        snprintf(path, sizeof path, "%s/%s/expect.szs", dir, id);
        uint8_t *expect = slurp(path, &en);
        Buf dec = {0}, out = {0}, z = {0};
        Sarc s;
        if (!stock || !expect || !yaz0_decompress(stock, sn, &dec) || !sarc_open(&s, dec.p, dec.n)) {
            printf("FAIL %s: open\n", id); fail++; continue;
        }
        const uint8_t **files = calloc(s.count, sizeof *files);
        size_t *sizes = calloc(s.count, sizeof *sizes);
        Buf *bufs = calloc(s.count, sizeof *bufs);
        snprintf(path, sizeof path, "%s/%s/ops.txt", dir, id);
        FILE *ops = fopen(path, "r");
        char op[1024];
        bool ok = ops != NULL;
        while (ok && fgets(op, sizeof op, ops)) {
            op[strcspn(op, "\n")] = 0;
            char kind = op[0];
            char *name = op + 2, *file = strchr(name, '\t');
            *file++ = 0;
            int i = sarc_find(&s, name);
            snprintf(path, sizeof path, "%s/%s/%s", dir, id, file);
            size_t dn;
            uint8_t *d = slurp(path, &dn);
            if (i < 0 || !d) { ok = false; break; }
            if (kind == 'D') {
                ok = delta_apply(dec.p + s.e[i].start, s.e[i].end - s.e[i].start, d, dn, &bufs[i]);
                free(d);
            } else { bufs[i].p = d; bufs[i].n = dn; }
            files[i] = bufs[i].p; sizes[i] = bufs[i].n;
        }
        if (ops) fclose(ops);
        ok = ok && sarc_repack(&s, files, sizes, &out) && yaz0_compress(out.p, out.n, stock, &z);
        bool same = ok && z.n == en && !memcmp(z.p, expect, en);
        printf("%s %s\n", same ? "ok  " : "FAIL", id);
        same ? pass++ : fail++;
        for (int i = 0; i < s.count; i++) buf_free(&bufs[i]);
        free(bufs); free(files); free(sizes);
        sarc_close(&s); buf_free(&dec); buf_free(&out); buf_free(&z); free(stock); free(expect);
    }
    printf("\npass %d  fail %d\n", pass, fail);
    return fail != 0;
}
