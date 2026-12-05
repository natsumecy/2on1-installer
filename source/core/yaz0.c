// Yaz0, ported from twoonone/formats/yaz0.py (same match search, same output bytes).
#include <stdlib.h>
#include <string.h>
#include "yaz0.h"

bool yaz0_decompress(const uint8_t *in, size_t n, Buf *out) {
    out->n = 0;
    if (n < 16 || memcmp(in, "Yaz0", 4)) return buf_put(out, in, n);
    uint32_t expected = rd32be(in + 4);
    if (!buf_reserve(out, expected)) return false;
    size_t p = 16, o = 0;
    uint8_t *d = out->p;
    while (o < expected) {
        if (p >= n) return false;
        uint8_t mask = in[p++];
        for (int bit = 7; bit >= 0 && o < expected; bit--) {
            if (mask & (1 << bit)) {
                if (p >= n) return false;
                d[o++] = in[p++];
                continue;
            }
            if (p + 1 >= n) return false;
            size_t dist = ((in[p] & 15) << 8) + in[p + 1] + 1;
            size_t len = in[p] >> 4;
            p += 2;
            if (len) len += 2;
            else { if (p >= n) return false; len = in[p++] + 18; }
            if (dist > o || o + len > expected) return false;
            for (size_t i = 0; i < len; i++, o++) d[o] = d[o - dist];
        }
    }
    out->n = expected;
    return true;
}

// Position history per 3-byte key, as the Python dict of lists: at most 64 entries; when a 65th
// is appended the oldest 32 are dropped (33 remain).
typedef struct { uint32_t key; uint8_t len, cap; uint32_t *pos; } Hist;
typedef struct { Hist *t; size_t cap, used; } Table;

static Hist *slot(Table *tb, uint32_t key) {
    size_t m = tb->cap - 1, i = (key * 2654435761u) & m;
    while (tb->t[i].key != UINT32_MAX && tb->t[i].key != key) i = (i + 1) & m;
    return &tb->t[i];
}

static bool grow(Table *tb) {
    Table nt = {calloc(tb->cap * 2, sizeof(Hist)), tb->cap * 2, tb->used};
    if (!nt.t) return false;
    for (size_t i = 0; i < nt.cap; i++) nt.t[i].key = UINT32_MAX;
    for (size_t i = 0; i < tb->cap; i++)
        if (tb->t[i].key != UINT32_MAX) *slot(&nt, tb->t[i].key) = tb->t[i];
    free(tb->t);
    *tb = nt;
    return true;
}

static Hist *find(Table *tb, uint32_t key, bool create) {
    Hist *e = slot(tb, key);
    if (e->key == key || !create) return e->key == key ? e : NULL;
    if ((tb->used + 1) * 2 > tb->cap) { if (!grow(tb)) return NULL; e = slot(tb, key); }
    e->key = key; e->len = e->cap = 0; e->pos = NULL;
    tb->used++;
    return e;
}

static void table_free(Table *tb) {
    for (size_t i = 0; i < tb->cap; i++) if (tb->t[i].key != UINT32_MAX) free(tb->t[i].pos);
    free(tb->t);
}

#define KEY3(d, i) ((uint32_t)(d)[i] << 16 | (d)[(i) + 1] << 8 | (d)[(i) + 2])

bool yaz0_compress(const uint8_t *data, size_t n, const uint8_t header[16], Buf *out) {
    out->n = 0;
    if (!buf_put(out, header, 16)) return false;
    wr32be(out->p + 4, (uint32_t)n);
    Table tb = {calloc(1 << 16, sizeof(Hist)), 1 << 16, 0};
    if (!tb.t) return false;
    for (size_t i = 0; i < tb.cap; i++) tb.t[i].key = UINT32_MAX;
    bool ok = true;
    size_t pos = 0;
    while (pos < n && ok) {
        size_t flags = out->n;
        ok = buf_byte(out, 0);
        for (int bit = 7; bit >= 0 && ok; bit--) {
            if (pos == n) break;
            size_t best = 0, dist = 0;
            size_t limit = n - pos < 273 ? n - pos : 273;
            if (limit >= 3) {
                Hist *e = find(&tb, KEY3(data, pos), false);
                for (int k = e ? e->len - 1 : -1; k >= 0; k--) {
                    size_t prev = e->pos[k], back = pos - prev;
                    if (back > 4096) break;
                    size_t end = 3;
                    while (end < limit && data[prev + end] == data[pos + end]) end++;
                    if (end > best) { best = end; dist = back - 1; }
                    if (best == limit) break;
                }
            }
            if (best >= 3) {
                uint8_t t[3];
                if (best >= 18) { t[0] = dist >> 8; t[1] = dist & 255; t[2] = best - 18; ok = buf_put(out, t, 3); }
                else { t[0] = (best - 2) << 4 | dist >> 8; t[1] = dist & 255; ok = buf_put(out, t, 2); }
            } else {
                out->p[flags] |= 1 << bit;
                ok = buf_byte(out, data[pos]);
                best = 1;
            }
            // Python also records the shorter keys of the last two bytes; a lookup needs three
            // bytes (limit >= 3), so those entries are never read and are skipped here.
            for (size_t i = pos; i < pos + best && ok; i++) {
                if (i + 3 > n) continue;
                Hist *e = find(&tb, KEY3(data, i), true);
                if (!e) { ok = false; break; }
                if (e->len == e->cap) {
                    uint8_t nc = e->cap ? (e->cap * 2 > 65 ? 65 : e->cap * 2) : 4;
                    uint32_t *np = realloc(e->pos, nc * sizeof(uint32_t));
                    if (!np) { ok = false; break; }
                    e->pos = np; e->cap = nc;
                }
                e->pos[e->len++] = (uint32_t)i;
                if (e->len > 64) { memmove(e->pos, e->pos + 32, 33 * sizeof(uint32_t)); e->len = 33; }
            }
            pos += best;
        }
    }
    table_free(&tb);
    return ok;
}
