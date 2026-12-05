// Host test: build every pack target from the stock romfs and compare with the Python output.
// usage: host_pack <pack> <stock-romfs> <basic-out/atmosphere/contents>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <CommonCrypto/CommonDigest.h>
#include "../source/core/pack.h"

static void sha1(void *dst, const void *src, size_t n) { CC_SHA1(src, (CC_LONG)n, dst); }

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
    size_t pn;
    uint8_t *pd = slurp(argv[1], &pn);
    Pack p;
    if (!pd || !pack_parse(&p, pd, pn)) { puts("bad pack"); return 2; }
    int pass = 0, fail = 0;
    for (uint32_t i = 0; i < p.count; i++) {
        char path[512];
        size_t sn, en;
        snprintf(path, sizeof path, "%s/%s", argv[2], p.t[i].path);
        uint8_t *s = slurp(path, &sn);
        snprintf(path, sizeof path, "%s/%s", argv[3], p.t[i].path);
        uint8_t *e = slurp(path, &en);
        Buf out = {0};
        const char *why = "missing file";
        bool ok = s && e && pack_build(&p.t[i], s, sn, sha1, &out, &why);
        // ZCMP output is recompressed by this zlib; pack_build already checked the payload
        bool same = ok && (p.t[i].kind == KIND_ZCMP || (out.n == en && !memcmp(out.p, e, en)));
        if (!same) printf("FAIL %s: %s\n", p.t[i].path, ok ? "bytes differ" : why);
        same ? pass++ : fail++;
        buf_free(&out); free(s); free(e);
    }
    printf("pass %d  fail %d  (of %u)\n", pass, fail, p.count);
    pack_free(&p);
    return fail != 0;
}
