#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <zlib.h>
#include "pack.h"
#include "yaz0.h"
#include "sarc.h"
#include "delta.h"
#include "texops.h"

static bool parse_ops(const uint8_t *d, size_t n, size_t *po, uint32_t nops, PackOp **out) {
    size_t o = *po;
    PackOp *ops = calloc(nops ? nops : 1, sizeof(PackOp));
    if (!ops) return false;
    for (uint32_t k = 0; k < nops; k++) {
        PackOp *op = &ops[k];
        if (o + 3 > n) { free(ops); return false; }
        op->type = d[o]; uint16_t nl = rd16le(d + o + 1); o += 3;
        if (o + nl + 4 > n || nl >= sizeof op->name) { free(ops); return false; }
        memcpy(op->name, d + o, nl); o += nl;
        op->size = rd32le(d + o); o += 4;
        if (o + op->size > n) { free(ops); return false; }
        op->data = d + o; o += op->size;
    }
    *out = ops; *po = o;
    return true;
}

bool pack_parse(Pack *p, const uint8_t *d, size_t n) {
    memset(p, 0, sizeof *p);
    uint32_t version = n >= 8 ? rd32le(d + 4) : 0;
    if (n < 12 || memcmp(d, "2O1P", 4) || (version != 2 && version != 3)) return false;
    size_t o = 12;
#define NEED(k) do { if (o + (k) > n) { pack_free(p); return false; } } while (0)
    // Files this app always manages even if an older pack does not list them (packs made before
    // 0.2.2, e.g. 23.0.1's, lack the Wi-Fi settings sounds HOME sounds now also install).
    static const char *const ALWAYS[] = {"0100000000001006/romfs/sound/netConnect.bfsar"};
    uint32_t listed = rd32le(d + 8), na = sizeof ALWAYS / sizeof *ALWAYS;
    if (listed > 100000) return false;
    p->managed = calloc(listed + na, sizeof *p->managed);
    if (!p->managed) return false;
    for (uint32_t i = 0; i < listed; i++) {
        NEED(2); uint16_t l = rd16le(d + o); o += 2;
        NEED(l);
        if (l >= sizeof p->managed[i]) { pack_free(p); return false; }
        memcpy(p->managed[p->nmanaged++], d + o, l); o += l;
    }
    for (uint32_t k = 0; k < na; k++) {
        bool have = false;
        for (uint32_t i = 0; i < p->nmanaged && !have; i++) have = !strcmp(p->managed[i], ALWAYS[k]);
        if (!have) snprintf(p->managed[p->nmanaged++], sizeof p->managed[0], "%s", ALWAYS[k]);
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
        if (!parse_ops(d, n, &o, t->nops, &t->ops)) { pack_free(p); return false; }
    }
    if (version == 3) {
        NEED(4);
        p->npro = rd32le(d + o); o += 4;
        p->pro = calloc(p->npro ? p->npro : 1, sizeof(PackPro));
        if (!p->pro) { pack_free(p); return false; }
        for (uint32_t i = 0; i < p->npro; i++) {
            PackPro *e = &p->pro[i];
            NEED(2); uint16_t pl = rd16le(d + o); o += 2;
            NEED(pl + 1 + 20 + 4);
            if (pl >= sizeof e->path) { pack_free(p); return false; }
            memcpy(e->path, d + o, pl); o += pl;
            e->mask = d[o++];
            memcpy(e->expect_sha1, d + o, 20); o += 20;
            e->nops = rd32le(d + o); o += 4;
            if (!parse_ops(d, n, &o, e->nops, &e->ops)) { pack_free(p); return false; }
        }
    }
    return o == n;
}

void pack_free(Pack *p) {
    for (uint32_t i = 0; p->t && i < p->count; i++) free(p->t[i].ops);
    for (uint32_t i = 0; p->pro && i < p->npro; i++) free(p->pro[i].ops);
    free(p->t);
    free(p->pro);
    p->pro = NULL; p->npro = 0;
    free(p->managed);
    p->t = NULL; p->count = 0; p->managed = NULL; p->nmanaged = 0;
}

bool pack_add_managed(Pack *p, const char *path) {
    if (strlen(path) >= sizeof p->managed[0]) return false;
    for (uint32_t i = 0; i < p->nmanaged; i++) if (!strcmp(p->managed[i], path)) return true;
    char (*m)[160] = realloc(p->managed, (p->nmanaged + 1) * sizeof *m);
    if (!m) return false;
    p->managed = m;
    snprintf(p->managed[p->nmanaged++], sizeof p->managed[0], "%s", path);
    return true;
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

static bool apply_op(const PackOp *op, Sarc *s, const uint8_t *dec, const uint8_t **files, size_t *sizes, Buf *bufs, const char **why) {
    int i = sarc_find(s, op->name);
    if (i < 0) return fail(why, "file not in archive");
    bool ok;
    if (op->type == OP_DELTA)
        ok = delta_apply(dec + s->e[i].start, s->e[i].end - s->e[i].start, op->data, op->size, &bufs[i]) || fail(why, "delta");
    else ok = apply_textures(op, dec + s->e[i].start, s->e[i].end - s->e[i].start, &bufs[i], why);
    files[i] = bufs[i].p; sizes[i] = bufs[i].n;
    return ok;
}

static bool in_pro(const PackPro *pro, const char *name) {
    for (uint32_t k = 0; pro && k < pro->nops; k++) if (!strcmp(pro->ops[k].name, name)) return true;
    return false;
}

static bool build_szs(const PackTarget *t, const PackPro *pro, const uint8_t *stock, size_t n, Buf *out, const char **why) {
    Buf dec = {0}, sar = {0};
    Sarc s;
    if (!yaz0_decompress(stock, n, &dec)) return fail(why, "yaz0 decompress");
    if (!sarc_open(&s, dec.p, dec.n)) { buf_free(&dec); return fail(why, "sarc"); }
    const uint8_t **files = calloc(s.count, sizeof *files);
    size_t *sizes = calloc(s.count, sizeof *sizes);
    Buf *bufs = calloc(s.count, sizeof *bufs);
    bool ok = files && sizes && bufs;
    for (uint32_t k = 0; ok && k < t->nops; k++)
        if (!in_pro(pro, t->ops[k].name)) ok = apply_op(&t->ops[k], &s, dec.p, files, sizes, bufs, why);
    for (uint32_t k = 0; ok && pro && k < pro->nops; k++) ok = apply_op(&pro->ops[k], &s, dec.p, files, sizes, bufs, why);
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

const PackPro *pack_pro(const Pack *p, const PackTarget *t, uint32_t mask) {
    uint32_t have = 0;                       // the Pro features this file has entries for
    for (uint32_t i = 0; i < p->npro; i++) if (!strcmp(p->pro[i].path, t->path)) have |= p->pro[i].mask;
    if (!(mask & have)) return NULL;
    for (uint32_t i = 0; i < p->npro; i++)
        if (!strcmp(p->pro[i].path, t->path) && p->pro[i].mask == (mask & have)) return &p->pro[i];
    return NULL;
}

bool pack_build(const PackTarget *t, const uint8_t *stock, size_t n, Sha1Fn sha1, Buf *out, const char **why) {
    return pack_build_pro(t, NULL, true, stock, n, sha1, out, NULL, why);
}

bool pack_build_pro(const PackTarget *t, const PackPro *pro, bool pro_strict, const uint8_t *stock, size_t n,
                    Sha1Fn sha1, Buf *out, bool *ref_same, const char **why) {
    uint8_t h[20];
    if (ref_same) *ref_same = true;
    sha1(h, stock, n);
    if (memcmp(h, t->stock_sha1, 20)) return fail(why, "stock file differs (firmware?)");
    out->n = 0;
    bool ok;
    if (pro && t->kind != KIND_SZS) return fail(why, "bad Pro entry");
    if (t->kind == KIND_SZS) ok = build_szs(t, pro, stock, n, out, why);
    else if (t->kind == KIND_ZCMP) return build_zcmp(t, stock, n, sha1, out, why);
    else if (t->kind == KIND_RAW && t->nops == 1)
        ok = delta_apply(stock, n, t->ops[0].data, t->ops[0].size, out) || fail(why, "delta");
    else return fail(why, "bad target");
    if (!ok) return false;
    sha1(h, out->p, out->n);
    if (!pro) return !memcmp(h, t->expect_sha1, 20) || fail(why, "result differs");
    bool same = !memcmp(h, pro->expect_sha1, 20);
    if (ref_same) *ref_same = same;
    return same || !pro_strict || fail(why, "result differs");
}
