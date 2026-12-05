// See ns2tex.h. Port of twoonone/ns2inputs.py (_textures, _deswizzle, decode).
#include <stdlib.h>
#include <string.h>
#include "ns2tex.h"
#include "tex.h"
#include "../third_party/astc/astc.h"

static uint32_t r32(const uint8_t *p) { return p[0] | p[1] << 8 | p[2] << 16 | (uint32_t)p[3] << 24; }
static uint64_t r64(const uint8_t *p) { return r32(p) | (uint64_t)r32(p + 4) << 32; }

typedef struct { uint32_t fmt, w, h, layout, tile, size, comp; uint64_t data; } T;

static bool find(const uint8_t *b, size_t n, const char *name, T *t) {
    size_t len = strlen(name);
    for (size_t o = 0; o + 0x78 <= n; o++) {
        if (memcmp(b + o, "BRTI", 4)) continue;
        uint64_t at = r64(b + o + 0x60);
        if (at + 2 > n) continue;
        uint16_t nl = b[at] | b[at + 1] << 8;
        if (nl != len || at + 2 + nl > n || memcmp(b + at + 2, name, len)) continue;
        t->tile = b[o + 0x12] | b[o + 0x13] << 8;
        t->fmt = r32(b + o + 0x1c);
        t->w = r32(b + o + 0x24); t->h = r32(b + o + 0x28);
        t->layout = r32(b + o + 0x34);
        t->size = r32(b + o + 0x50);
        t->comp = r32(b + o + 0x58);
        uint64_t ptrs = r64(b + o + 0x70);
        if (ptrs + 8 > n) return false;
        t->data = r64(b + ptrs);
        return t->data <= n && t->size <= n - t->data && t->w && t->h && t->w <= 4096 && t->h <= 4096;
    }
    return false;
}

// successor block-linear -> linear: address bits a4..a8 = y0, y1, x4, y2, x5
static void deswizzle2(const uint8_t *src, size_t sn, uint8_t *out, uint32_t wb, uint32_t hb, uint32_t bpe, uint32_t bh) {
    size_t gw = ((size_t)wb * bpe + 63) / 64;
    memset(out, 0, (size_t)wb * hb * bpe);
    for (uint32_t y = 0; y < hb; y++)
        for (uint32_t x = 0; x < wb; x++) {
            size_t xb = (size_t)x * bpe;
            size_t a = (y / (8 * bh)) * 512 * bh * gw + (xb / 64) * 512 * bh + ((y % (8 * bh)) / 8) * 512;
            a += (xb % 16) + (y & 1) * 16 + ((y >> 1) & 1) * 32 + ((xb >> 4) & 1) * 64 + ((y >> 2) & 1) * 128 + ((xb >> 5) & 1) * 256;
            if (a + bpe <= sn) memcpy(out + ((size_t)y * wb + x) * bpe, src + a, bpe);
        }
}

bool ns2tex_rgba(const uint8_t *b, size_t n, const char *name, uint8_t **rgba, uint32_t *W, uint32_t *H) {
    T t;
    if (!find(b, n, name, &t)) return false;
    uint32_t kind = t.fmt >> 8, bpe = kind == 0x1d ? 8 : (kind == 0x1e || kind == 0x2d) ? 16 : 0;
    if (!bpe) return false;
    uint32_t wb = (t.w + 3) / 4, hb = (t.h + 3) / 4, pw = wb * 4, ph = hb * 4;
    uint8_t *lin = malloc((size_t)wb * hb * bpe);
    uint8_t *dec = calloc((size_t)pw * ph, 4);                     // BGRA, as texture2ddecoder
    uint8_t *out = malloc((size_t)t.w * t.h * 4);
    bool ok = false;
    if (!lin || !dec || !out) goto done;
    if (t.tile == 1) {
        if ((size_t)wb * hb * bpe > t.size) goto done;
        memcpy(lin, b + t.data, (size_t)wb * hb * bpe);
    } else deswizzle2(b + t.data, t.size, lin, wb, hb, bpe, 1u << (t.layout & 7));
    if (kind == 0x2d) {
        if (!decode_astc(lin, pw, ph, 4, 4, (uint32_t *)dec)) goto done;
    } else {
        for (size_t i = 0; i < (size_t)pw * ph; i++) dec[4 * i + 3] = 255;
        uint8_t *r = malloc((size_t)pw * ph), *g = malloc((size_t)pw * ph);
        if (!r || !g) { free(r); free(g); goto done; }
        if (kind == 0x1d) bc4_decode_image(lin, pw, ph, r);
        else bc5_decode_image(lin, pw, ph, r, g);
        for (size_t i = 0; i < (size_t)pw * ph; i++) { dec[4 * i + 2] = r[i]; if (kind == 0x1e) dec[4 * i + 1] = g[i]; }
        free(r); free(g);
    }
    // crop, BGRA -> RGBA, then the channel mapping (0 zero, 1 one, 2..5 = R, G, B, A)
    for (uint32_t y = 0; y < t.h; y++)
        for (uint32_t x = 0; x < t.w; x++) {
            const uint8_t *s = dec + ((size_t)y * pw + x) * 4;
            uint8_t src[6] = {0, 255, s[2], s[1], s[0], s[3]};
            uint8_t *o = out + ((size_t)y * t.w + x) * 4;
            for (int c = 0; c < 4; c++) { uint32_t k = (t.comp >> (8 * c)) & 0xff; o[c] = k < 6 ? src[k] : 0; }
        }
    *rgba = out; out = NULL; *W = t.w; *H = t.h;
    ok = true;
done:
    free(lin); free(dec); free(out);
    return ok;
}
