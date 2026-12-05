#include <stdlib.h>
#include <string.h>
#include <zlib.h>
#include "pack.h"
#include "yaz0.h"
#include "sarc.h"
#include "delta.h"
#include "texops.h"

bool pack_parse(Pack *p, const uint8_t *d, size_t n) {
    memset(p, 0, sizeof *p);
    if (n < 12 || memcmp(d, "2O1P", 4) || rd32le(d + 4) != 2) return false;
    size_t o = 12;
#define NEED(k) do { if (o + (k) > n) { pack_free(p); return false; } } while (0)
    p->nmanaged = rd32le(d + 8);
    p->managed = calloc(p->nmanaged ? p->nmanaged : 1, sizeof *p->managed);
    if (!p->managed) return false;
    for (uint32_t i = 0; i < p->nmanaged; i++) {
        NEED(2); uint16_t l = rd16le(d + o); o += 2;
        NEED(l);
        if (l >= sizeof p->managed[i]) { pack_free(p); return false; }
        memcpy(p->managed[i], d + o, l); o += l;
    }
    NEED(4);
    p->count = rd32le(d + o); o += 4;
    p->t = calloc(p->count ? p->count : 1, sizeof(PackTarget));
    if (!p->t) { pack_free(p); return false; }
    for (uint32_t i = 0; i < p->count; i++) {
        PackTarget *t = &p->t[i];
        NEED(2); uint16_t pl = rd16le(d + o); o += 2;
        NEED(pl + 1 + 40 + 4);
        if (pl >= sizeof t->path) { pack_free(p); return false; }
        memcpy(t->path, d + o, pl); o += pl;
        t->tid = strtoull(t->path, NULL, 16);
        t->kind = d[o++];
        memcpy(t->stock_sha1, d + o, 20); o += 20;
        memcpy(t->expect_sha1, d + o, 20); o += 20;
        t->nops = rd32le(d + o); o += 4;
        t->ops = calloc(t->nops ? t->nops : 1, sizeof(PackOp));
        if (!t->ops) { pack_free(p); return false; }
        for (uint32_t k = 0; k < t->nops; k++) {
            PackOp *op = &t->ops[k];
            NEED(3); op->type = d[o]; uint16_t nl = rd16le(d + o + 1); o += 3;
            NEED(nl + 4);
            if (nl >= sizeof op->name) { pack_free(p); return false; }
            memcpy(op->name, d + o, nl); o += nl;
            op->size = rd32le(d + o); o += 4;
            NEED(op->size);
            op->data = d + o; o += op->size;
        }
    }
    return o == n;
}

void pack_free(Pack *p) {
    for (uint32_t i = 0; p->t && i < p->count; i++) free(p->t[i].ops);
    free(p->t);
    free(p->managed);
    p->t = NULL; p->count = 0; p->managed = NULL; p->nmanaged = 0;
}

static bool fail(const char **why, const char *w) { *why = w; return false; }

static bool apply_textures(const PackOp *op, const uint8_t *stock, size_t n, Buf *out, const char **why) {
    if (op->size < 4) return fail(why, "textures op");
    uint32_t dl = rd32le(op->data);
    if (4 + (size_t)dl + 2 > op->size) return fail(why, "textures op");
    if (!delta_apply(stock, n, op->data + 4, dl, out)) return fail(why, "delta");
    size_t o = 4 + dl;
    uint16_t count = rd16le(op->data + o); o += 2;
    for (uint16_t k = 0; k < count; k++) {
        if (o + 3 > op->size) return fail(why, "textures op");
        int id = op->data[o]; uint16_t nl = rd16le(op->data + o + 1); o += 3;
        char name[128];
        if (nl >= sizeof name || o + nl > op->size) return fail(why, "textures op");
        memcpy(name, op->data + o, nl); name[nl] = 0; o += nl;
        if (!texop_apply(id, name, stock, n, out->p, out->n, why)) return false;
    }
    return true;
}

static bool build_szs(const PackTarget *t, const uint8_t *stock, size_t n, Buf *out, const char **why) {
    Buf dec = {0}, sar = {0};
    Sarc s;
    if (!yaz0_decompress(stock, n, &dec)) return fail(why, "yaz0 decompress");
    if (!sarc_open(&s, dec.p, dec.n)) { buf_free(&dec); return fail(why, "sarc"); }
    const uint8_t **files = calloc(s.count, sizeof *files);
    size_t *sizes = calloc(s.count, sizeof *sizes);
    Buf *bufs = calloc(s.count, sizeof *bufs);
    bool ok = files && sizes && bufs;
    for (uint32_t k = 0; ok && k < t->nops; k++) {
        const PackOp *op = &t->ops[k];
        int i = sarc_find(&s, op->name);
        if (i < 0) { ok = fail(why, "file not in archive"); break; }
        if (op->type == OP_DELTA)
            ok = delta_apply(dec.p + s.e[i].start, s.e[i].end - s.e[i].start, op->data, op->size, &bufs[i]) || fail(why, "delta");
        else ok = apply_textures(op, dec.p + s.e[i].start, s.e[i].end - s.e[i].start, &bufs[i], why);
        files[i] = bufs[i].p; sizes[i] = bufs[i].n;
    }
    ok = ok && (sarc_repack(&s, files, sizes, &sar) || fail(why, "sarc repack"));
    ok = ok && (yaz0_compress(sar.p, sar.n, stock, out) || fail(why, "yaz0 compress"));
    for (int i = 0; bufs && i < s.count; i++) buf_free(&bufs[i]);
    free(bufs); free(files); free(sizes);
    sarc_close(&s); buf_free(&dec); buf_free(&sar);
    return ok;
}

static bool build_zcmp(const PackTarget *t, const uint8_t *stock, size_t n, Sha1Fn sha1, Buf *out, const char **why) {
    if (n < 0x80 || memcmp(stock, "ZCMP", 4) || t->nops != 1) return fail(why, "zcmp");
    uLongf dn = rd32le(stock + 0x10);
    uint8_t *dec = malloc(dn);
    if (!dec || uncompress(dec, &dn, stock + 0x80, n - 0x80) != Z_OK) { free(dec); return fail(why, "zlib"); }
    Buf mid = {0};
    bool ok = delta_apply(dec, dn, t->ops[0].data, t->ops[0].size, &mid) || fail(why, "delta");
    free(dec);
    uint8_t h[20];
    if (ok) { sha1(h, mid.p, mid.n); ok = !memcmp(h, t->expect_sha1, 20) || fail(why, "result differs"); }
    uLongf cn = compressBound(mid.n);
    ok = ok && buf_reserve(out, 0x80 + cn);
    if (ok) {
        out->n = 0;
        buf_put(out, stock, 0x80);
        wr32le(out->p + 0x10, (uint32_t)mid.n);
        ok = compress2(out->p + 0x80, &cn, mid.p, mid.n, 9) == Z_OK || fail(why, "zlib compress");
        out->n = 0x80 + cn;
    }
    buf_free(&mid);
    return ok;
}

bool pack_build(const PackTarget *t, const uint8_t *stock, size_t n, Sha1Fn sha1, Buf *out, const char **why) {
    uint8_t h[20];
    sha1(h, stock, n);
    if (memcmp(h, t->stock_sha1, 20)) return fail(why, "stock file differs (firmware?)");
    out->n = 0;
    bool ok;
    if (t->kind == KIND_SZS) ok = build_szs(t, stock, n, out, why);
    else if (t->kind == KIND_ZCMP) return build_zcmp(t, stock, n, sha1, out, why);
    else if (t->kind == KIND_RAW && t->nops == 1)
        ok = delta_apply(stock, n, t->ops[0].data, t->ops[0].size, out) || fail(why, "delta");
    else return fail(why, "bad target");
    if (!ok) return false;
    sha1(h, out->p, out->n);
    return !memcmp(h, t->expect_sha1, 20) || fail(why, "result differs");
}
