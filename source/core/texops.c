// Stock-derived texture operations, ported from twoonone/patches (see texops.h).
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include "tex.h"
#include "texops.h"
#include "ns2art.h"
#include "ns2hud.h"

static const Ns2Art *g_art;
static Ns2Hud *g_hud;
void texops_set_art(const Ns2Art *a) { g_art = a; }
void texops_set_hud(Ns2Hud *h) { g_hud = h; }

static bool fail(const char **why, const char *w) { *why = w; return false; }

// Swizzled BC image from per-block bytes (bpe 8 or 16) into the output texture.
static bool put_blocks(uint8_t *out, size_t out_n, const Tex *t, const uint8_t *lin, uint32_t wb, uint32_t hb, uint32_t bpe) {
    size_t sz = swizzled_size(wb, hb, bpe, t->bh);
    if (sz > t->size || t->data + sz > out_n) return false;
    swizzle(lin, out + t->data, wb, hb, bpe, t->bh);
    return true;
}

static uint8_t *decode_bc5(const uint8_t *b, const Tex *t, uint32_t *W, uint32_t *H, uint8_t **g) {
    uint32_t wb = (t->w + 3) / 4, hb = (t->h + 3) / 4;
    uint8_t *lin = malloc((size_t)wb * hb * 16), *r = malloc((size_t)wb * hb * 16);
    *g = malloc((size_t)wb * hb * 16);
    if (!lin || !r || !*g) { free(lin); free(r); free(*g); return NULL; }
    deswizzle(b + t->data, t->size, lin, wb, hb, 16, t->bh);
    bc5_decode_image(lin, wb * 4, hb * 4, r, *g);
    free(lin);
    *W = wb * 4; *H = hb * 4;
    return r;
}

static void blocks_of(const uint8_t *img, uint32_t w, uint32_t bx, uint32_t by, uint8_t px[16]) {
    for (int p = 0; p < 16; p++) px[p] = img[(by * 4 + p / 4) * w + bx * 4 + p % 4];
}

// ---- 1: notification icons ----
static bool ovl_white(const uint8_t *s, size_t sn, const Tex *st, uint8_t *out, size_t on, const Tex *ot, const char **why) {
    (void)sn;
    if (st->fmt >> 8 != 0x1e || st->comp != 0x03020202) return fail(why, "ovl: not BC5 grey/alpha");
    uint32_t W, H;
    uint8_t *g, *r = decode_bc5(s, st, &W, &H, &g);
    if (!r) return fail(why, "out of memory");
    uint32_t wb = W / 4, hb = H / 4;
    uint8_t *lin = malloc((size_t)wb * hb * 16);
    bool ok = lin != NULL;
    for (uint32_t by = 0; ok && by < hb; by++)
        for (uint32_t bx = 0; bx < wb; bx++) {
            uint8_t a[16], c[16];
            for (int p = 0; p < 16; p++) {
                size_t i = (by * 4 + p / 4) * W + bx * 4 + p % 4;
                a[p] = (uint8_t)rint((double)g[i] * (double)r[i] / 255);
                c[p] = 255;
            }
            bc4_encode(c, lin + ((size_t)by * wb + bx) * 16);
            bc4_encode(a, lin + ((size_t)by * wb + bx) * 16 + 8);
        }
    ok = ok && (put_blocks(out, on, ot, lin, wb, hb, 16) || fail(why, "ovl: size"));
    free(lin); free(r); free(g);
    return ok;
}

// ---- 2: game card silhouettes ----
#define SS 8
static void rounded_cov(uint32_t h, uint32_t w, double x0, double y0, double x1, double y1, double r, double *cov) {
    for (uint32_t y = 0; y < h; y++)
        for (uint32_t x = 0; x < w; x++) {
            int n = 0;
            for (int sy = 0; sy < SS; sy++)
                for (int sx = 0; sx < SS; sx++) {
                    double X = (x * SS + sx + 0.5) / SS, Y = (y * SS + sy + 0.5) / SS;
                    double cx = X < x0 + r ? x0 + r : X > x1 - r ? x1 - r : X;
                    double cy = Y < y0 + r ? y0 + r : Y > y1 - r ? y1 - r : Y;
                    if (X >= x0 && X < x1 && Y >= y0 && Y < y1 && (X - cx) * (X - cx) + (Y - cy) * (Y - cy) <= r * r) n++;
                }
            cov[y * w + x] = n / 64.0;
        }
}

static bool card_round(const uint8_t *s, size_t sn, const Tex *st, uint8_t *out, size_t on, const Tex *ot, const char **why) {
    (void)sn;
    if (st->fmt >> 8 != 0x1d || st->comp != 0x02010101 || st->w % 4 || st->h % 4) return fail(why, "card: not BC4");
    uint32_t w = st->w, h = st->h, wb = w / 4, hb = h / 4;
    uint8_t *lin = malloc((size_t)wb * hb * 8), *a = malloc((size_t)w * h);
    double *o = malloc(sizeof(double) * w * h), *outer = malloc(sizeof(double) * w * h), *inner = malloc(sizeof(double) * w * h);
    bool ok = lin && a && o && outer && inner;
    if (ok) {
        deswizzle(s + st->data, st->size, lin, wb, hb, 8, st->bh);
        bc4_decode_image(lin, w, h, a);
        int x0 = w, y0 = h, x1 = -1, y1 = -1;
        for (uint32_t y = 0; y < h; y++) for (uint32_t x = 0; x < w; x++)
            if (a[y * w + x] >= 128) { if ((int)x < x0) x0 = x; if ((int)y < y0) y0 = y; if ((int)x > x1) x1 = x; if ((int)y > y1) y1 = y; }
        x1++; y1++;
        double r = 0.1 * (x1 - x0);
        int run = 0, lim = (x1 - x0) < (y1 - y0) ? x1 - x0 : y1 - y0;
        while (run < lim && a[(y0 + run) * w + x0 + run] >= 128) run++;
        for (size_t i = 0; i < (size_t)w * h; i++) o[i] = a[i];
        rounded_cov(h, w, x0, y0, x1, y1, r, outer);
        if (run > (x1 - x0) / 3) {
            for (size_t i = 0; i < (size_t)w * h; i++) o[i] = o[i] * outer[i];
        } else {
            double ri = r - run > 0 ? r - run : 0.0;
            rounded_cov(h, w, x0 + run, y0 + run, x1 - run, y1 - run, ri, inner);
            int c = (int)ceil(r) + run + 1;
            int ys[2][2] = {{y0, y0 + c}, {y1 - c, y1}}, xs[2][2] = {{x0, x0 + c}, {x1 - c, x1}};
            for (int cy = 0; cy < 2; cy++) for (int cx = 0; cx < 2; cx++)
                for (int y = ys[cy][0]; y < ys[cy][1]; y++) for (int x = xs[cx][0]; x < xs[cx][1]; x++) {
                    if (y < 0 || x < 0 || y >= (int)h || x >= (int)w) continue;
                    double ring = outer[y * w + x] - inner[y * w + x];
                    ring = ring < 0 ? 0 : ring > 1 ? 1 : ring;
                    o[y * w + x] = ring * 255;
                }
        }
        for (uint32_t by = 0; by < hb; by++) for (uint32_t bx = 0; bx < wb; bx++) {
            uint8_t px[16];
            for (int p = 0; p < 16; p++) px[p] = (uint8_t)rint(o[(by * 4 + p / 4) * w + bx * 4 + p % 4]);
            bc4_encode(px, lin + ((size_t)by * wb + bx) * 8);
        }
        ok = put_blocks(out, on, ot, lin, wb, hb, 8) || fail(why, "card: size");
    } else fail(why, "out of memory");
    free(lin); free(a); free(o); free(outer); free(inner);
    return ok;
}

// ---- 3: launch glow ----
static bool launch_glow(const uint8_t *s, size_t sn, const Tex *st, uint8_t *out, size_t on, const Tex *ot, const char **why) {
    (void)sn;
    if (st->fmt >> 8 != 0x1e) return fail(why, "glow: not BC5");
    const double C = 38.0;
    uint32_t W, H, w = st->w, h = st->h;
    uint8_t *g, *r = decode_bc5(s, st, &W, &H, &g);
    if (!r) return fail(why, "out of memory");
    double *prof = malloc(sizeof(double) * w), *al = malloc(sizeof(double) * w * h), *gg = malloc(sizeof(double) * W * H);
    uint8_t *lin = malloc((size_t)W * H);
    bool ok = prof && al && gg && lin;
    if (ok) {
        for (uint32_t x = 0; x < w; x++) prof[x] = g[(h - 10) * W + x];
        for (uint32_t y = 0; y < h; y++) for (uint32_t x = 0; x < w; x++) {
            double xx = x + 0.5, yy = y + 0.5, sd = xx < yy ? xx : yy;
            if (xx < C && yy < C) sd = C - hypot(C - xx, C - yy);
            double v = sd - 0.5, res;                         // np.interp over 0..w-1
            if (v < 0) res = prof[0];
            else if (v >= w - 1) res = prof[w - 1];
            else {
                uint32_t j = (uint32_t)floor(v);
                if (v == j) res = prof[j];
                else res = (prof[j + 1] - prof[j]) / 1.0 * (v - j) + prof[j];
            }
            al[y * w + x] = res < 0 ? 0 : res > 255 ? 255 : res;
        }
        for (uint32_t y = 0; y < H; y++) for (uint32_t x = 0; x < W; x++) {
            uint32_t sy = y < h ? y : h - 1, sx = x < w ? x : w - 1;
            gg[y * W + x] = al[sy * w + sx];
        }
        uint32_t wb = W / 4, hb = H / 4;
        uint8_t *blk = lin;
        uint8_t *bl = malloc((size_t)wb * hb * 16);
        ok = bl != NULL;
        for (uint32_t by = 0; ok && by < hb; by++) for (uint32_t bx = 0; bx < wb; bx++) {
            uint8_t c[16], a[16];
            for (int p = 0; p < 16; p++) { c[p] = 255; a[p] = (uint8_t)(gg[(by * 4 + p / 4) * W + bx * 4 + p % 4] + 0.5); }
            bc4_encode(c, bl + ((size_t)by * wb + bx) * 16);
            bc4_encode(a, bl + ((size_t)by * wb + bx) * 16 + 8);
        }
        (void)blk;
        ok = ok && (put_blocks(out, on, ot, bl, wb, hb, 16) || fail(why, "glow: size"));
        free(bl);
    } else fail(why, "out of memory");
    free(prof); free(al); free(gg); free(lin); free(r); free(g);
    return ok;
}

// ---- 4: start ring atlas cell 0 ----
static bool vgc_cell0(const uint8_t *s, size_t sn, const Tex *st, uint8_t *out, size_t on, const Tex *ot, const char **why) {
    (void)sn;
    if (st->w != 128 || st->h != 128 || st->fmt != 0x1d01 || ot->fmt >> 8 != 0x1d) return fail(why, "vgc: unexpected texture");
    uint8_t *lin = malloc(32 * 32 * 8), *img = malloc(128 * 128);
    if (!lin || !img) { free(lin); free(img); return fail(why, "out of memory"); }
    deswizzle(s + st->data, st->size, lin, 32, 32, 8, st->bh);
    bc4_decode_image(lin, 128, 128, img);
    uint32_t owb = (ot->w + 3) / 4, gw = (owb * 8 + 63) / 64;
    bool ok = true;
    for (uint32_t by = 0; by < 32 && ok; by++) for (uint32_t bx = 0; bx < 32; bx++) {
        uint8_t px[16];
        blocks_of(img, 128, bx, by, px);
        size_t a = ot->data + gob_addr(bx * 8, by, gw, ot->bh);
        if (a + 8 > on) { ok = fail(why, "vgc: size"); break; }
        bc4_encode(px, out + a);
    }
    free(lin); free(img);
    return ok;
}

// ---- 5/6: Settings logos ----
static double *decode_bc1_rgb(const uint8_t *s, const Tex *t) {
    uint32_t wb = (t->w + 3) / 4, hb = (t->h + 3) / 4;
    uint8_t *lin = malloc((size_t)wb * hb * 8);
    double *rgb = malloc(sizeof(double) * t->w * t->h * 3);
    if (!lin || !rgb) { free(lin); free(rgb); return NULL; }
    deswizzle(s + t->data, t->size, lin, wb, hb, 8, t->bh);
    for (uint32_t by = 0; by < hb; by++) for (uint32_t bx = 0; bx < wb; bx++) {
        uint8_t px[16][3];
        bc1_decode_block(lin + ((size_t)by * wb + bx) * 8, px);
        for (int p = 0; p < 16; p++) {
            uint32_t y = by * 4 + p / 4, x = bx * 4 + p % 4;
            if (y < t->h && x < t->w) for (int k = 0; k < 3; k++) rgb[(y * t->w + x) * 3 + k] = px[p][k];
        }
    }
    free(lin);
    return rgb;
}

static uint8_t clip8(double v) { v = rint(v); return v < 0 ? 0 : v > 255 ? 255 : (uint8_t)v; }

// BC3 (alpha BC4 + colour BC1) of an image padded to multiples of 4 with zeros.
static bool put_bc3(uint8_t *out, size_t on, const Tex *ot, const double *rgb, const double *alpha, uint32_t w, uint32_t h) {
    uint32_t wb = (w + 3) / 4, hb = (h + 3) / 4;
    uint8_t *lin = malloc((size_t)wb * hb * 16);
    if (!lin) return false;
    for (uint32_t by = 0; by < hb; by++) for (uint32_t bx = 0; bx < wb; bx++) {
        uint8_t a[16], c[16][3];
        for (int p = 0; p < 16; p++) {
            uint32_t y = by * 4 + p / 4, x = bx * 4 + p % 4;
            bool in = y < h && x < w;
            a[p] = in ? clip8(alpha[y * w + x]) : 0;
            for (int k = 0; k < 3; k++) c[p][k] = in ? clip8(rgb[(y * w + x) * 3 + k]) : 0;
        }
        bc4_encode(a, lin + ((size_t)by * wb + bx) * 16);
        bc1_encode(c, lin + ((size_t)by * wb + bx) * 16 + 8);
    }
    bool ok = put_blocks(out, on, ot, lin, wb, hb, 16);
    free(lin);
    return ok;
}

static void dilate(uint8_t *m, uint32_t w, uint32_t h, int n) {
    uint8_t *d = malloc((size_t)w * h);
    for (int it = 0; it < n; it++) {
        memcpy(d, m, (size_t)w * h);
        for (uint32_t y = 0; y < h; y++) for (uint32_t x = 0; x < w; x++) {
            size_t i = y * w + x;
            if (y > 0 && m[i - w]) d[i] = 1;
            if (y + 1 < h && m[i + w]) d[i] = 1;
            if (x > 0 && m[i - 1]) d[i] = 1;
            if (x + 1 < w && m[i + 1]) d[i] = 1;
        }
        memcpy(m, d, (size_t)w * h);
    }
    free(d);
}

static double minc(const double *c) { double m = c[0]; if (c[1] < m) m = c[1]; if (c[2] < m) m = c[2]; return m; }
static double maxc(const double *c) { double m = c[0]; if (c[1] > m) m = c[1]; if (c[2] > m) m = c[2]; return m; }
static int cmpd(const void *a, const void *b) { double x = *(const double *)a, y = *(const double *)b; return x < y ? -1 : x > y; }

static bool mii_logo(const uint8_t *s, size_t sn, const Tex *st, uint8_t *out, size_t on, const Tex *ot, const char **why) {
    (void)sn;
    if (st->fmt >> 8 != 0x1a) return fail(why, "mii: not BC1");
    uint32_t w = st->w, h = st->h;
    double *rgb = decode_bc1_rgb(s, st), *alpha = malloc(sizeof(double) * w * h);
    uint8_t *white = malloc(w * h), *bg = calloc(w * h, 1), *rim = malloc(w * h);
    uint32_t *q = malloc(sizeof(uint32_t) * w * h * 2);
    double *vals = malloc(sizeof(double) * w * h);
    bool ok = rgb && alpha && white && bg && rim && q && vals;
    if (ok) {
        for (size_t i = 0; i < (size_t)w * h; i++) white[i] = minc(rgb + 3 * i) >= 232;
        size_t qh = 0, qt = 0;
        // seeds in the same order as the Python deque (columns 0 and w-1 per row, then rows 0, h-1)
        for (uint32_t y = 0; y < h; y++) { uint32_t xs[2] = {0, w - 1}; for (int k = 0; k < 2; k++) if (white[y * w + xs[k]]) q[qt++] = y * w + xs[k]; }
        for (uint32_t x = 0; x < w; x++) { uint32_t ys[2] = {0, h - 1}; for (int k = 0; k < 2; k++) if (white[ys[k] * w + x]) q[qt++] = ys[k] * w + x; }
        for (size_t i = 0; i < qt; i++) bg[q[i]] = 1;
        while (qh < qt) {
            uint32_t i = q[qh++], y = i / w, x = i % w;
            int d[4][2] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}};
            for (int k = 0; k < 4; k++) {
                int ny = y + d[k][0], nx = x + d[k][1];
                if (ny >= 0 && ny < (int)h && nx >= 0 && nx < (int)w && white[ny * w + nx] && !bg[ny * w + nx]) { bg[ny * w + nx] = 1; q[qt++] = ny * w + nx; }
            }
        }
        memcpy(rim, bg, w * h);
        dilate(rim, w, h, 2);
        for (size_t i = 0; i < (size_t)w * h; i++) rim[i] = rim[i] && !bg[i];
        double outline[3] = {60, 110, 115.0};
        size_t nv = 0;
        for (size_t i = 0; i < (size_t)w * h; i++) if (rim[i] && minc(rgb + 3 * i) < 160) nv++;
        if (nv) for (int k = 0; k < 3; k++) {
            size_t m = 0;
            for (size_t i = 0; i < (size_t)w * h; i++) if (rim[i] && minc(rgb + 3 * i) < 160) vals[m++] = rgb[3 * i + k];
            qsort(vals, m, sizeof(double), cmpd);
            outline[k] = m % 2 ? vals[m / 2] : (vals[m / 2 - 1] + vals[m / 2]) / 2;
        }
        double lum_o = (outline[0] + outline[1] + outline[2]) / 3;
        double den = 255 - lum_o > 1 ? 255 - lum_o : 1;
        for (size_t i = 0; i < (size_t)w * h; i++) {
            alpha[i] = bg[i] ? 0.0 : 255.0;
            if (rim[i]) {
                double m = (rgb[3 * i] + rgb[3 * i + 1] + rgb[3 * i + 2]) / 3;
                double a = (255 - m) / den;
                a = a < 0 ? 0 : a > 1 ? 1 : a;
                alpha[i] = a * 255;
            }
            if (rim[i] || bg[i]) for (int k = 0; k < 3; k++) rgb[3 * i + k] = outline[k];
        }
        ok = put_bc3(out, on, ot, rgb, alpha, w, h) || fail(why, "mii: size");
    } else fail(why, "out of memory");
    free(rgb); free(alpha); free(white); free(bg); free(rim); free(q); free(vals);
    return ok;
}

static bool amiibo_logo(const uint8_t *s, size_t sn, const Tex *st, uint8_t *out, size_t on, const Tex *ot, const char **why) {
    (void)sn;
    if (st->fmt >> 8 != 0x1a) return fail(why, "amiibo: not BC1");
    uint32_t w = st->w, h = st->h;
    size_t n = (size_t)w * h;
    double *rgb = decode_bc1_rgb(s, st), *sat = malloc(sizeof(double) * n);
    uint8_t *marks = malloc(n);
    double *big_rgb = calloc(n * 2 * 3, sizeof(double)), *big_a = calloc(n * 2, sizeof(double));
    bool ok = rgb && sat && marks && big_rgb && big_a;
    if (ok) {
        for (size_t i = 0; i < n; i++) { sat[i] = maxc(rgb + 3 * i) - minc(rgb + 3 * i); marks[i] = sat[i] > 40; }
        dilate(marks, w, h, 1);
        for (size_t i = 0; i < n; i++) marks[i] = marks[i] && minc(rgb + 3 * i) < 250;
        for (size_t i = 0; i < n; i++) {
            double la = 0;
            if (!marks[i]) {
                la = 255 - (rgb[3 * i] + rgb[3 * i + 1] + rgb[3 * i + 2]) / 3;
                la = la < 0 ? 0 : la > 255 ? 255 : la;
                if (la < 8) la = 0;
            }
            for (int k = 0; k < 3; k++) big_rgb[3 * i + k] = 255;
            big_a[i] = la;
        }
        for (uint32_t y = 0; y < h; y++) for (uint32_t x = 0; x < w; x++) {
            size_t i = y * w + x;
            if (!marks[i]) continue;
            int y0 = y >= 3 ? y - 3 : 0, y1 = y + 4 < h ? y + 4 : h, x0 = x >= 3 ? x - 3 : 0, x1 = x + 4 < w ? x + 4 : w;
            int by = y0, bx = x0;
            double best = -1;
            for (int yy = y0; yy < y1; yy++) for (int xx = x0; xx < x1; xx++)
                if (sat[yy * w + xx] > best) { best = sat[yy * w + xx]; by = yy; bx = xx; }
            const double *c = rgb + 3 * (by * w + bx);
            double num = (255 - rgb[3 * i]) + (255 - rgb[3 * i + 1]) + (255 - rgb[3 * i + 2]);
            double d = (255 - c[0]) + (255 - c[1]) + (255 - c[2]);
            double a = num / (d > 1 ? d : 1);
            a = a < 0 ? 0 : a > 1 ? 1 : a;
            size_t j = n + i;
            for (int k = 0; k < 3; k++) big_rgb[3 * j + k] = c[k] < 0 ? 0 : c[k] > 255 ? 255 : c[k];
            big_a[j] = a * 255;
        }
        ok = put_bc3(out, on, ot, big_rgb, big_a, w, 2 * h) || fail(why, "amiibo: size");
    } else fail(why, "out of memory");
    free(rgb); free(sat); free(marks); free(big_rgb); free(big_a);
    return ok;
}

bool texop_apply(int op, const char *name, const uint8_t *stock, size_t sn, uint8_t *out, size_t on, const char **why) {
    Tex st, ot;
    if (op == TEXOP_NS2) {
        if (!g_art) return fail(why, "successor icons not loaded");
        return ns2art_texture(g_art, name, out, on, why);
    }
    if (op == TEXOP_HUD) {
        if (!g_hud) return fail(why, "successor HUD font not loaded");
        return ns2hud_texture(g_hud, name, out, on, why);
    }
    if (!tex_find(stock, sn, name, &st)) return fail(why, "texture not in stock");
    if (!tex_find(out, on, name, &ot)) return fail(why, "texture not in template");
    switch (op) {
    case TEXOP_OVL_WHITE: return ovl_white(stock, sn, &st, out, on, &ot, why);
    case TEXOP_CARD_ROUND: return card_round(stock, sn, &st, out, on, &ot, why);
    case TEXOP_LAUNCH_GLOW: return launch_glow(stock, sn, &st, out, on, &ot, why);
    case TEXOP_VGC_CELL0: return vgc_cell0(stock, sn, &st, out, on, &ot, why);
    case TEXOP_MII_LOGO: return mii_logo(stock, sn, &st, out, on, &ot, why);
    case TEXOP_AMIIBO_LOGO: return amiibo_logo(stock, sn, &st, out, on, &ot, why);
    }
    return fail(why, "unknown texture op");
}
