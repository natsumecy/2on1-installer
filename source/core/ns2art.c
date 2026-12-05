// See ns2art.h. Each function names the 2on1-ui code it reproduces. numpy's float32 / float64 rules
// are followed operation by operation (float = numpy float32, double = float64; Python scalars
// meeting a float32 array become float32 first), means over 8 x 8 supersamples use numpy's order
// (rows one after another, each row summed pairwise). Needs -ffp-contract=off.
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include "ns2art.h"
#include "ns2tex.h"
#include "pilimg.h"
#include "tex.h"

#define C ART_CELL
#define SS 8

const char *const ART_CARD_NAMES[ART_CARDS] = {
    "HomeBalloonCard01In", "HomeBalloonCard01Out", "HomeBalloonCardInOutline",
    "HomeBalloonCardOutOutline", "HomeBalloonCardDashline"};

static bool fail(const char **why, const char *w) { if (why) *why = w; return false; }

// numpy mean of an 8 x 8 block (row r0.., column c0.. of an array `stride` wide)
static float mean8f(const float *a, size_t stride) {
    float s = 0;
    for (int j = 0; j < SS; j++) {
        const float *v = a + (size_t)j * stride;
        s = s + (((v[0] + v[1]) + (v[2] + v[3])) + ((v[4] + v[5]) + (v[6] + v[7])));
    }
    return s / 64.0f;
}
static double mean8d(const double *a, size_t stride) {
    double s = 0;
    for (int j = 0; j < SS; j++) {
        const double *v = a + (size_t)j * stride;
        s = s + (((v[0] + v[1]) + (v[2] + v[3])) + ((v[4] + v[5]) + (v[6] + v[7])));
    }
    return s / 64.0;
}
static double clipd(double v, double lo, double hi) { return v < lo ? lo : v > hi ? hi : v; }
static float clipf(float v, float lo, float hi) { return v < lo ? lo : v > hi ? hi : v; }
// (clip(v, 0, 1) * 255 + 0.5).astype(uint8)
static uint8_t u8d(double v) { return (uint8_t)(clipd(v, 0, 1) * 255 + 0.5); }
static uint8_t u8f(float v) { return (uint8_t)(clipf(v, 0, 1) * 255.0f + 0.5f); }

// ---------- navanim.common.ev: hermite keys (frame, value, slope) ----------
typedef struct { double f, v, s; } Key;
static double ev(const Key *k, int n, double f) {
    for (int i = 0; i + 1 < n; i++) {
        double f0 = k[i].f, f1 = k[i + 1].f;
        if (f1 > f0 && f0 <= f && f <= f1) {
            double d = f1 - f0, t = (f - f0) / d, t2 = pow(t, 2), t3 = pow(t, 3);
            return (2 * t3 - 3 * t2 + 1) * k[i].v + (t3 - 2 * t2 + t) * d * k[i].s
                 + (-2 * t3 + 3 * t2) * k[i + 1].v + (t3 - t2) * d * k[i + 1].s;
        }
    }
    return f < k[0].f ? k[0].v : k[n - 1].v;
}
#define N(a) ((int)(sizeof a / sizeof a[0]))

// ---------- source alphas ----------
static uint8_t *src_alpha(const uint8_t *bntx, size_t n, const char *name, int *w, int *h) {
    uint8_t *rgba; uint32_t tw, th;
    if (!ns2tex_rgba(bntx, n, name, &rgba, &tw, &th)) return NULL;
    uint8_t *a = malloc((size_t)tw * th);
    if (a) for (size_t i = 0; i < (size_t)tw * th; i++) a[i] = rgba[4 * i + 3];
    free(rgba);
    *w = (int)tw; *h = (int)th;
    return a;
}

// bbox of a > thr: x0, x1 (exclusive), y0, y1
static bool bbox(const uint8_t *a, int w, int h, int thr, int *x0, int *x1, int *y0, int *y1) {
    *x0 = w; *x1 = -1; *y0 = h; *y1 = -1;
    for (int y = 0; y < h; y++)
        for (int x = 0; x < w; x++)
            if (a[(size_t)y * w + x] > thr) {
                if (x < *x0) *x0 = x;
                if (x > *x1) *x1 = x;
                if (y < *y0) *y0 = y;
                if (y > *y1) *y1 = y;
            }
    if (*x1 < 0) return false;
    (*x1)++; (*y1)++;
    return true;
}

// threshold at 128 then box down by SS (ns2_icons: hard edge, then Image.BOX)
static bool hard_down(uint8_t *hi, int w, int h, uint8_t *out) {
    for (size_t i = 0; i < (size_t)w * SS * h * SS; i++) hi[i] = hi[i] >= 128 ? 255 : 0;
    return pil_resize(hi, w * SS, h * SS, w, h, PIL_BOX, NULL, 0, 0, w, h, out);
}

// resize() of the whole image then crop(window): window parts outside the resized image are 0
static bool resize_crop(const uint8_t *in, int iw, int ih, int ow, int oh, int filter,
                        int x0, int y0, int x1, int y1, uint8_t *out) {
    int cx0 = x0 < 0 ? 0 : x0, cy0 = y0 < 0 ? 0 : y0, cx1 = x1 > ow ? ow : x1, cy1 = y1 > oh ? oh : y1;
    int w = x1 - x0;
    memset(out, 0, (size_t)w * (y1 - y0));
    if (cx1 <= cx0 || cy1 <= cy0) return true;
    uint8_t *t = malloc((size_t)(cx1 - cx0) * (cy1 - cy0));
    if (!t || !pil_resize(in, iw, ih, ow, oh, filter, NULL, cx0, cy0, cx1, cy1, t)) { free(t); return false; }
    for (int y = cy0; y < cy1; y++)
        memcpy(out + (size_t)(y - y0) * w + (cx0 - x0), t + (size_t)(y - cy0) * (cx1 - cx0), cx1 - cx0);
    free(t);
    return true;
}

// ns2_icons.render(png, x0, x1, y0, y1) with w 64, h 56, pad 200
static bool icon_render(const uint8_t *a, int aw, int ah, int bx0, int bx1, int by0, int by1, uint8_t out[56 * 64]) {
    const int W = 64, H = 56, PAD = 200;
    int pw = aw + 2 * PAD, ph = ah + 2 * PAD;
    uint8_t *src = calloc((size_t)pw * ph, 1);
    if (!src) return false;
    for (int y = 0; y < ah; y++) memcpy(src + (size_t)(y + PAD) * pw + PAD, a + (size_t)y * aw, aw);
    int sx0, sx1, sy0, sy1;
    bool ok = bbox(src, pw, ph, 128, &sx0, &sx1, &sy0, &sy1);
    uint8_t *crop = NULL, *hi = NULL;
    if (ok) {
        int bw = bx1 - bx0, bh = by1 - by0, sw = sx1 - sx0, sh = sy1 - sy0;
        double s = (double)(bw > bh ? bw : bh) / (double)(sw > sh ? sw : sh);
        double cx = (double)(sx0 + sx1) / 2, cy = (double)(sy0 + sy1) / 2;
        double tx = (bx0 + bx1) / 2.0, ty = (by0 + by1) / 2.0;
        double box[4] = {cx - tx / s, cy - ty / s, cx + (W - tx) / s, cy + (H - ty) / s};
        int c[4];
        for (int i = 0; i < 4; i++) c[i] = (int)nearbyint(box[i] * SS);
        int cw = c[2] - c[0], ch = c[3] - c[1];
        crop = malloc((size_t)cw * ch);
        hi = malloc((size_t)W * SS * H * SS);
        ok = crop && hi && cw > 0 && ch > 0
            && resize_crop(src, pw, ph, pw * SS, ph * SS, PIL_BICUBIC, c[0], c[1], c[2], c[3], crop)
            && pil_resize(crop, cw, ch, W * SS, H * SS, PIL_BICUBIC, NULL, 0, 0, W * SS, H * SS, hi)
            && hard_down(hi, W, H, out);
    }
    free(src); free(crop); free(hi);
    return ok;
}

// ns2_icons.render_centred(png, width, w, h) (pad 0)
static bool render_centred(const uint8_t *a, int aw, int ah, double width, int w, int h, uint8_t *out) {
    int x0, x1, y0, y1;
    if (!bbox(a, aw, ah, 128, &x0, &x1, &y0, &y1)) return false;
    double s = width / (x1 - x0), cx = (double)(x0 + x1) / 2, cy = (double)(y0 + y1) / 2;
    double box[4] = {cx - (double)w / 2 / s, cy - (double)h / 2 / s, cx + (double)w / 2 / s, cy + (double)h / 2 / s};
    if (box[0] < 0 || box[1] < 0 || box[2] > aw || box[3] > ah) return false;      // Pillow refuses these
    uint8_t *hi = malloc((size_t)w * SS * h * SS);
    bool ok = hi && pil_resize(a, aw, ah, w * SS, h * SS, PIL_BICUBIC, box, 0, 0, w * SS, h * SS, hi)
              && hard_down(hi, w, h, out);
    free(hi);
    return ok;
}

// header_icons.render(png, span) (size 64)
static bool header_render(const uint8_t *a, int aw, int ah, double span_px, uint8_t out[64 * 64]) {
    int x0, x1, y0, y1;
    if (!bbox(a, aw, ah, 128, &x0, &x1, &y0, &y1)) return false;
    int span = x1 - x0 > y1 - y0 ? x1 - x0 : y1 - y0;
    double s = span_px / span, cx = (double)(x0 + x1) / 2, cy = (double)(y0 + y1) / 2;
    double half = 64 / s / 2;
    double box[4] = {(cx - half) * 8, (cy - half) * 8, (cx + half) * 8, (cy + half) * 8};
    uint8_t *big = malloc((size_t)aw * 8 * ah * 8);
    bool ok = big && pil_resize(a, aw, ah, aw * 8, ah * 8, PIL_BICUBIC, NULL, 0, 0, aw * 8, ah * 8, big)
              && pil_resize(big, aw * 8, ah * 8, 64, 64, PIL_BOX, box, 0, 0, 64, 64, out);
    free(big);
    return ok;
}

// notification.header_icon_alpha (42 x 83, the icon twice)
static bool news_header(const uint8_t *a, int aw, int ah, uint8_t out[83 * 42]) {
    const int W = 42, H = 83;
    const double SPAN = 39.0, CEN[2][2] = {{20.5, 21.0}, {20.5, 62.5}};
    int x0, x1, y0, y1;
    if (!bbox(a, aw, ah, 127, &x0, &x1, &y0, &y1)) return false;
    double s = SPAN / (x1 - x0), cx = (double)(x0 + x1) / 2, cy = (double)(y0 + y1) / 2;
    size_t n = (size_t)W * SS * H * SS;
    uint8_t *m = calloc(n, 1), *t = malloc(n);
    if (!m || !t) { free(m); free(t); return false; }
    for (int i = 0; i < 2; i++) {
        double k = 1 / (s * SS);
        double mat[6] = {k, 0, cx - CEN[i][0] / s, 0, k, cy - CEN[i][1] / s};
        pil_affine_bicubic(a, aw, ah, W * SS, H * SS, mat, t);
        for (size_t j = 0; j < n; j++) if (t[j] > m[j]) m[j] = t[j];
    }
    for (int y = 0; y < H; y++)
        for (int x = 0; x < W; x++) {
            int sum = 0;                                     // integers: the mean is exact
            for (int j = 0; j < SS; j++)
                for (int i = 0; i < SS; i++) sum += m[(size_t)(y * SS + j) * W * SS + x * SS + i];
            out[y * W + x] = (uint8_t)(sum / 64.0 + 0.5);
        }
    free(m); free(t);
    return true;
}

// ---------- navanim ----------
static void icon_cell(const uint8_t *icon, int off, uint8_t *cell) {
    memset(cell, 0, C * C);
    memcpy(cell + off * C, icon, 56 * C);
}

// ctrl.atlas() cell 0: icon / 255 * 255 + 0.5
static void ctrl_cell0(const uint8_t *icon, uint8_t *cell) {
    memset(cell, 0, C * C);
    for (int i = 0; i < 56 * C; i++) cell[i] = (uint8_t)(icon[i] / 255.0 * 255 + 0.5);
}

// news.rrect over the cell's supersampled grid at one sample
static bool rrect(double X, double Y, double x0, double y0, double x1, double y1, double r) {
    double m = r;
    if ((x1 - x0) / 2 < m) m = (x1 - x0) / 2;
    if ((y1 - y0) / 2 < m) m = (y1 - y0) / 2;
    r = m > 0.01 ? m : 0.01;
    double cx = clipd(X, x0 + r, x1 - r), cy = clipd(Y, y0 + r, y1 - r);
    return X >= x0 && X <= x1 && Y >= y0 && Y <= y1 && ((X - cx) * (X - cx) + (Y - cy) * (Y - cy) <= r * r);
}
static bool news_lines(double X, double Y) {
    static const double L[3][4] = {{29, 24, 46, 27}, {29, 33, 46, 36}, {29, 42, 46, 45}};
    for (int i = 0; i < 3; i++) if (rrect(X, Y, L[i][0], L[i][1], L[i][2], L[i][3], 0.6)) return true;
    return false;
}
// news.final_filled()
static void news_final(const uint8_t *cell0, uint8_t *out) {
    for (int y = 0; y < C; y++)
        for (int x = 0; x < C; x++) {
            int ni = 0, nc = 0;
            for (int j = 0; j < SS; j++)
                for (int i = 0; i < SS; i++) {
                    double X = (x * SS + i + 0.5) / SS, Y = (y * SS + j + 0.5) / SS;
                    ni += rrect(X, Y, 24, 17, 51, 52, 1);
                    nc += news_lines(X, Y);
                }
            double inner = (uint8_t)(ni / 64.0 * 255 + 0.5) / 255.0, cut = (uint8_t)(nc / 64.0 * 255 + 0.5) / 255.0;
            double base = cell0[y * C + x] / 255.0;
            out[y * C + x] = u8d((base > inner ? base : inner) - cut);
        }
}

// vgc.render(f)
static const Key VGC_Y[] = {{0, 0, 0}, {0, 0, -24}, {10, -35, 0}, {15, -35, 0}, {15, -35, 7}, {20, 0, 0}};
static const Key VGC_W[] = {{0, 42, 0}, {5, 52, 0}, {16, 52, 0}, {16, 52, -2.5}, {20, 42, -2.5}, {20, 42, 0}};
static void vgc_render(const float card[56 * C], int f, uint8_t *out) {
    const double K = 0.77, CY = 28.0;
    const int OFF = 4;
    static float c[C * C], moved[56 * C];
    memset(c, 0, sizeof c);
    memset(moved, 0, sizeof moved);
    double dy = -ev(VGC_Y, N(VGC_Y), f) * K;                     // shift_down(card(), dy)
    int k = (int)floor(dy);
    double t = dy - k;
    for (int pass = 0; pass < 2; pass++) {
        int kk = k + pass;
        double w = pass ? t : 1 - t;
        if (w == 0 || kk >= 56 || kk < 0) continue;
        float wf = (float)w;
        for (int r = kk; r < 56; r++)
            for (int x = 0; x < C; x++) moved[r * C + x] += card[(r - kk) * C + x] * wf;
    }
    double clip_y = CY + 27 * K;
    for (int r = 0; r < 56; r++) {
        double cov = clipd(clip_y - r, 0, 1);
        for (int x = 0; x < C; x++) c[(OFF + r) * C + x] = (float)((double)moved[r * C + x] * cov);
    }
    double w = ev(VGC_W, N(VGC_W), f) * K, h = 5 * K, rr = h / 2;
    for (int y = 0; y < C; y++)
        for (int x = 0; x < C; x++) {
            int cnt = 0;
            for (int j = 0; j < SS; j++)
                for (int i = 0; i < SS; i++) {
                    double X = (x * SS + i + 0.5) / SS, Y = (y * SS + j + 0.5) / SS - OFF;
                    double cx = clipd(X, 32 - w / 2 + rr, 32 + w / 2 - rr);
                    cnt += (X - cx) * (X - cx) + (Y - clip_y) * (Y - clip_y) <= rr * rr;
                }
            float line = (float)cnt / 64.0f, v = c[y * C + x];
            out[y * C + x] = u8f(v + line * (1 - v));
        }
}

// power.render(f, GAP_OPEN) (the gap fill's alpha stays 0, so it adds nothing)
static const Key PW_SCALE[] = {{0, 1.1, 0}, {5, 1.1, 0}, {5, 1.1, -0.02}, {10, 1.0, -0.02}, {10, 1.0, 0}};
static const Key PW_BAR[] = {{0, 0, 0}, {10, 0, 0}, {10, 0, 7.522}, {15, 13, 0}};
static double sample(const float *img, int w, int h, double X, double Y) {
    double x = X - 0.5, y = Y - 0.5;
    int x0 = (int)floor(x), y0 = (int)floor(y);
    double fx = x - x0, fy = y - y0;
#define AT(yy, xx) ((yy) + 1 <= 0 || (yy) + 1 >= h + 1 || (xx) + 1 <= 0 || (xx) + 1 >= w + 1 ? 0.0 : (double)img[((yy)) * w + (xx)])
    return (AT(y0, x0) * (1 - fx) + AT(y0, x0 + 1) * fx) * (1 - fy) + (AT(y0 + 1, x0) * (1 - fx) + AT(y0 + 1, x0 + 1) * fx) * fy;
#undef AT
}
static void pwr_render(const float *ring, const float *bar, int f, uint8_t *out) {
    const double K = 0.78, ICX = 32.0, ICY = 27.4;
    const int OFF = 4;
    double s = ev(PW_SCALE, N(PW_SCALE), f), dy = (13 - ev(PW_BAR, N(PW_BAR), f)) * K;
    static double a[C * SS * C * SS];
    for (int yy = 0; yy < C * SS; yy++)
        for (int xx = 0; xx < C * SS; xx++) {
            double X = (xx + 0.5) / SS, Y = (yy + 0.5) / SS - OFF;
            double RX = ICX + (X - ICX) / s, RY = ICY + (Y - ICY) / s;
            double v = sample(ring, C, 56, RX, RY), b = sample(bar, C, 56, X, Y - dy);
            a[(size_t)yy * C * SS + xx] = v + b * (1 - v);
        }
    for (int y = 0; y < C; y++)
        for (int x = 0; x < C; x++) out[y * C + x] = u8d(mean8d(&a[(size_t)y * SS * C * SS + x * SS], C * SS));
}

// flood fill (4-neighbour) from (y, x) over cells where ok[] is set and inside rows [0, ymax)
static int flood(const bool *ok, int w, int ymax, int y0, int x0, uint8_t *mark, uint8_t label) {
    int *st = malloc(sizeof(int) * 2 * (size_t)w * ymax * 4 + 16), n = 0, cnt = 0;
    if (!st) return -1;
    st[n++] = y0; st[n++] = x0;
    while (n) {
        int x = st[--n], y = st[--n];
        if (y < 0 || y >= ymax || x < 0 || x >= w || mark[y * w + x] || !ok[y * w + x]) continue;
        mark[y * w + x] = label; cnt++;
        st[n++] = y + 1; st[n++] = x; st[n++] = y - 1; st[n++] = x;
        st[n++] = y; st[n++] = x + 1; st[n++] = y; st[n++] = x - 1;
    }
    free(st);
    return cnt;
}

// shop.atlas() cells 0..5: the outline icon, four fill wipes and the filled icon
static bool shop_cells(const uint8_t *icon, uint8_t out[6][C * C]) {
    const int W = 64, H = 56;
    double o[56 * 64], hole[56 * 64];
    bool freep[56 * 64];
    uint8_t seen[56 * 64] = {0};
    for (int i = 0; i < W * H; i++) { o[i] = icon[i] / 255.0; freep[i] = o[i] < 0.98; }
    if (flood(freep, W, H, 30, 32, seen, 1) < 0) return false;
    int cnt = 0;
    for (int i = 0; i < W * H; i++) { hole[i] = seen[i] ? 1.0 : 0.0; cnt += seen[i] != 0; }
    for (int x = 0; x < W; x++) if (seen[x]) return false;
    for (int y = 0; y < H; y++) if (seen[y * W]) return false;
    if (!(cnt < 0.6 * W * H)) return false;
    int bx0 = W, bx1 = -1;
    for (int x = 0; x < W; x++)
        for (int y = 0; y < H; y++) if (o[y * W + x] > 0.5) { if (x < bx0) bx0 = x; if (x > bx1) bx1 = x; break; }
    static const int WIPES[4] = {10, 19, 26, 34};
    for (int c = 0; c < 6; c++) {
        memset(out[c], 0, C * C);
        double edge = c >= 1 && c <= 4 ? (double)(bx0 + bx1 + 1) / 2 + (40 - 22 + WIPES[c - 1] - 39.5 - 0.5) * 0.78 : 0;
        for (int y = 0; y < H; y++)
            for (int x = 0; x < W; x++) {
                double v = o[y * W + x], t;
                if (c == 0) t = v;
                else if (c == 5) t = v > hole[y * W + x] ? v : hole[y * W + x];
                else {
                    double cov = clipd(edge - x, 0, 1), hc = hole[y * W + x] * cov;
                    t = v > hc ? v : hc;
                }
                out[c][y * C + x] = (uint8_t)(t * 255 + 0.5);
            }
    }
    return true;
}

// ---------- splay ----------
static const Key SP_TOP[] = {{0, 0, 0}, {0, 0, 0.167}, {6, 1, 0.167}, {6, 1, 0}};
static const Key SP_MID[] = {{0, 1, 0}, {6, 1, 0}, {6, 0.01, -0.165}, {6, 0.01, 0.198}, {11, 1, 0.198}, {11, 1, 0}};
static const Key SP_BTM[] = {{0, 1, 0}, {11, 1, 0}, {11, 0, -0.091}, {11, 0, 0.2}, {16, 1, 0.2}, {16, 1, 0}};
static const Key SP_WAVE[] = {{0, 20, 0}, {16, 18, 0}};
static const Key SP_ICON[] = {{16, 0, 0}, {19, 0, 0}, {19, -3, 0}, {22, 1, 0}};

// splay.shift_y: np.roll by floor(dy) and floor(dy) + 1, mixed linearly. dy is a numpy float64 (sy comes
// from the int64 bbox), so the mix is float64.
static void shift_y(const float *img, double dy, double *out) {
    int k = (int)floor(dy);
    double t = dy - k;
    for (int y = 0; y < 56; y++) {
        int ya = ((y - k) % 56 + 56) % 56, yb = ((y - k - 1) % 56 + 56) % 56;
        for (int x = 0; x < C; x++) out[y * C + x] = (double)img[ya * C + x] * (1 - t) + (double)img[yb * C + x] * t;
    }
}

static bool splay_cells(const uint8_t *icon, const uint8_t *fill_a, int fw, int fh, uint8_t out[23][C * C]) {
    static float o[56 * C], tray[56 * C], arcs[3][56 * C], fill[56 * C];
    static double tmp[56 * C], a[56 * C];
    static bool okp[56 * C];
    static uint8_t lab[56 * C];
    memset(lab, 0, sizeof lab);
    for (int i = 0; i < 56 * C; i++) { o[i] = (float)icon[i] / 255.0f; okp[i] = o[i] > 0.02f; }
    int n = 0, size[16] = {0};
    for (int y = 0; y < 56; y++)                             // splay.ns1_parts: components in scan order
        for (int x = 0; x < C; x++)
            if (okp[y * C + x] && !lab[y * C + x]) {
                if (++n > 4) return false;
                size[n] = flood(okp, C, 56, y, x, lab, (uint8_t)n);
            }
    if (n != 4) return false;
    int comps[4] = {1, 2, 3, 4};
    for (int i = 1; i < 4; i++)                              // stable sort, largest first
        for (int j = i; j > 0 && size[comps[j]] > size[comps[j - 1]]; j--) { int t = comps[j]; comps[j] = comps[j - 1]; comps[j - 1] = t; }
    int top[3];
    for (int i = 0; i < 3; i++) {
        top[i] = 99;
        for (int p = 0; p < 56 * C; p++) if (lab[p] == comps[i + 1]) { top[i] = p / C; break; }
    }
    int ord[3] = {0, 1, 2};
    for (int i = 1; i < 3; i++)
        for (int j = i; j > 0 && top[ord[j]] < top[ord[j - 1]]; j--) { int t = ord[j]; ord[j] = ord[j - 1]; ord[j - 1] = t; }
    for (int p = 0; p < 56 * C; p++) {
        tray[p] = lab[p] == comps[0] ? o[p] : 0;
        for (int i = 0; i < 3; i++) arcs[i][p] = lab[p] == comps[ord[i] + 1] ? o[p] : 0;
    }
    // fill_icon(): the filled icon (LANCZOS to 8x) mapped onto the tray box
    int x0 = C, x1 = -1, y0 = 56, y1 = -1;
    for (int y = 0; y < 56; y++)
        for (int x = 0; x < C; x++)
            if (tray[y * C + x] > 0.5f) { if (x < x0) x0 = x; if (x > x1) x1 = x; if (y < y0) y0 = y; if (y > y1) y1 = y; }
    if (x1 < 0) return false;
    x1++; y1++;
    double sx = (x1 - x0) / 58.0, sy = (y1 - y0) / 39.0;
    uint8_t *f8 = malloc((size_t)fw * fh), *big8 = malloc(640 * 640);
    float *samp = malloc(sizeof(float) * 56 * SS * C * SS);
    if (!f8 || !big8 || !samp) { free(f8); free(big8); free(samp); return false; }
    for (int i = 0; i < fw * fh; i++) f8[i] = (uint8_t)(((float)fill_a[i] / 255.0f) * 255.0f);
    bool ok = pil_resize(f8, fw, fh, 640, 640, PIL_LANCZOS, NULL, 0, 0, 640, 640, big8);
    for (int yy = 0; ok && yy < 56 * SS; yy++)
        for (int xx = 0; xx < C * SS; xx++) {
            double X = (xx + 0.5) / SS, Y = (yy + 0.5) / SS;
            double u = ((X - x0) / sx + 11) * 8, v = ((Y - y0) / sy + 24) * 8;
            long ui = (long)u, vi = (long)v;
            if (ui < 0) ui = 0;
            if (ui > 639) ui = 639;
            if (vi < 0) vi = 0;
            if (vi > 639) vi = 639;
            samp[(size_t)yy * C * SS + xx] = u >= 0 && u < 640 && v >= 0 && v < 640 ? (float)big8[vi * 640 + ui] / 255.0f : 0.0f;
        }
    for (int y = 0; ok && y < 56; y++)
        for (int x = 0; x < C; x++) fill[y * C + x] = mean8f(&samp[(size_t)y * SS * C * SS + x * SS], C * SS);
    free(f8); free(big8); free(samp);
    if (!ok) return false;
    icon_cell(icon, 4, out[0]);
    for (int f = 1; f <= 22; f++) {                          // render(state(f))
        memset(a, 0, sizeof a);
        bool has_tray, has_fill, has_arcs;
        double tray_y = 0, fill_y = 0, wave_y = 0, al[3] = {0};
        if (f >= 22) { has_fill = true; fill_y = 0.0; has_tray = false; has_arcs = false; }
        else if (f >= 19) { double iy = ev(SP_ICON, N(SP_ICON), f); has_fill = true; fill_y = -1.96 + iy; has_tray = true; tray_y = iy; has_arcs = false; }
        else {
            has_fill = false; has_tray = true; tray_y = 0.0; has_arcs = true; wave_y = ev(SP_WAVE, N(SP_WAVE), f);
            al[0] = ev(SP_TOP, N(SP_TOP), f); al[1] = ev(SP_MID, N(SP_MID), f); al[2] = ev(SP_BTM, N(SP_BTM), f);
        }
#define OVER(b) for (int p = 0; p < 56 * C; p++) a[p] = a[p] + (b) * (1 - a[p])
        if (has_tray) { shift_y(tray, -tray_y * sy, tmp); OVER(tmp[p]); }
        if (has_fill) { shift_y(fill, -fill_y * sy, tmp); OVER(tmp[p]); }
        if (has_arcs)
            for (int i = 0; i < 3; i++) { shift_y(arcs[i], (20 - wave_y) * sy, tmp); OVER(tmp[p] * al[i]); }
#undef OVER
        memset(out[f], 0, C * C);
        for (int p = 0; p < 56 * C; p++) out[f][4 * C + p] = u8f((float)a[p]);     // c (float32) = a
    }
    return true;
}

// ---------- all of it ----------
// ns2_icons.ICONS: successor icon, box x0, x1, y0, y1
static const struct { const char *tex; int b[4]; } ICONS[7] = {
    {"Icon80News_A", {10, 54, 6, 47}}, {"Icon80Shop_A", {11, 53, 5, 46}}, {"Icon80Album_A", {5, 51, 13, 46}},
    {"Icon80Splay_A", {10, 54, 10, 46}}, {"Icon80Ctrl_A", {5, 59, 1, 55}}, {"Icon80Vgc_A", {16, 48, 8, 48}},
    {"Icon80Sleep_A", {13, 51, 6, 48}}};
enum { I_NEWS, I_SHOP, I_PVR, I_SPLAY, I_CTRL, I_VGC, I_PWR };

bool ns2art_icon_alpha(const uint8_t *bntx, size_t n, int i, uint8_t out[56 * 64]) {
    int w, h;
    uint8_t *a = src_alpha(bntx, n, ICONS[i].tex, &w, &h);
    bool ok = a && icon_render(a, w, h, ICONS[i].b[0], ICONS[i].b[1], ICONS[i].b[2], ICONS[i].b[3], out);
    free(a);
    return ok;
}

static bool with_alpha(const uint8_t *bntx, size_t n, const char *name, bool (*fn)(const uint8_t *, int, int, void *), void *arg) {
    int w, h;
    uint8_t *a = src_alpha(bntx, n, name, &w, &h);
    bool ok = a && fn(a, w, h, arg);
    free(a);
    return ok;
}
static bool do_nso(const uint8_t *a, int w, int h, void *o) { return render_centred(a, w, h, 84, 128, 112, o); }
static bool do_hdr48(const uint8_t *a, int w, int h, void *o) { return header_render(a, w, h, 48.0, o); }
static bool do_hdr49(const uint8_t *a, int w, int h, void *o) { return header_render(a, w, h, 49.0, o); }
static bool do_hdr52(const uint8_t *a, int w, int h, void *o) { return header_render(a, w, h, 52.0, o); }
static bool do_ntf(const uint8_t *a, int w, int h, void *o) { return news_header(a, w, h, o); }

bool ns2art_make(Ns2Art *A, const uint8_t *bntx, size_t n, const char **why) {
    memset(A, 0, sizeof *A);
    static uint8_t icon[7][56 * 64];
    for (int i = 0; i < 7; i++)
        if (!ns2art_icon_alpha(bntx, n, i, icon[i])) return fail(why, "successor nav icon");
    ctrl_cell0(icon[I_CTRL], A->ctrl0);
    icon_cell(icon[I_PVR], 4, A->pvr0);
    icon_cell(icon[I_NEWS], 8, A->news0);
    news_final(A->news0, A->news_fin);
    // vgc: cell 0 + frames 1-10, 16-19
    icon_cell(icon[I_VGC], 4, A->vgc[0]);
    float card[56 * C];
    for (int i = 0; i < 56 * C; i++) card[i] = (float)icon[I_VGC][i] / 255.0f;
    static const int VF[14] = {1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 16, 17, 18, 19};
    for (int i = 0; i < 14; i++) vgc_render(card, VF[i], A->vgc[i + 1]);
    // power: cell 0 + frames 5-14; bar = pixels connected to the bar above the ring centre
    icon_cell(icon[I_PWR], 4, A->pwr[0]);
    {
        float o[56 * C], ring[56 * C], bar[56 * C];
        bool pos[56 * C];
        uint8_t m[56 * C] = {0};
        for (int i = 0; i < 56 * C; i++) { o[i] = (float)icon[I_PWR][i] / 255.0f; pos[i] = o[i] > 0; }
        if (flood(pos, C, 28, 8, 31, m, 1) < 0) return fail(why, "memory");
        for (int i = 0; i < 56 * C; i++) { bar[i] = m[i] ? o[i] : 0; ring[i] = m[i] ? 0 : o[i]; }
        for (int f = 5; f < 15; f++) pwr_render(ring, bar, f, A->pwr[f - 4]);
    }
    if (!shop_cells(icon[I_SHOP], A->shop)) return fail(why, "shop icon shape");
    {
        int fw, fh;
        uint8_t *fa = src_alpha(bntx, n, "Icon80SplayFill_A", &fw, &fh);
        bool ok = fa && splay_cells(icon[I_SPLAY], fa, fw, fh, A->splay);
        free(fa);
        if (!ok) return fail(why, "game share icon shape");
    }
    if (!with_alpha(bntx, n, "Icon80Nso_A", do_nso, A->nso)) return fail(why, "NSO icon");
    if (!with_alpha(bntx, n, "Icon80Set_A", do_hdr48, A->hdr_set) || !with_alpha(bntx, n, "Icon80Ctrl_A", do_hdr49, A->hdr_ctrl)
        || !with_alpha(bntx, n, "Icon80Album_A", do_hdr52, A->hdr_album)) return fail(why, "header icon");
    if (!with_alpha(bntx, n, "Icon80News_A", do_ntf, A->ntf)) return fail(why, "news header icon");
    for (int i = 0; i < ART_CARDS; i++)
        if (!ns2tex_rgba(bntx, n, ART_CARD_NAMES[i], &A->card[i], &A->card_w[i], &A->card_h[i])
            || A->card_w[i] % 4 || A->card_h[i] % 4) { ns2art_free(A); return fail(why, "game card icon"); }
    return true;
}

void ns2art_free(Ns2Art *A) {
    for (int i = 0; i < ART_CARDS; i++) { free(A->card[i]); A->card[i] = NULL; }
}

// ---------- into the template textures ----------
// BC4 blocks (or BC3: alpha block + white colour) of an alpha image at block (bx0, by0) of texture t
static void put_alpha(const Tex *t, uint8_t *data, const uint8_t *img, int w, int h, int px0, int py0, bool bc3) {
    uint32_t bpe = bc3 ? 16 : 8, wb = (t->w + 3) / 4, gw = (wb * bpe + 63) / 64;
    for (int by = 0; by < h / 4; by++)
        for (int bx = 0; bx < w / 4; bx++) {
            uint8_t px[16], *o = data + gob_addr((uint32_t)(px0 / 4 + bx) * bpe, (uint32_t)(py0 / 4 + by), gw, t->bh);
            for (int j = 0; j < 4; j++)
                for (int i = 0; i < 4; i++) px[j * 4 + i] = img[(by * 4 + j) * w + bx * 4 + i];
            bc4_encode(px, o);
            if (bc3) { static const uint8_t white[8] = {0xff, 0xff, 0xff, 0xff, 0, 0, 0, 0}; memcpy(o + 8, white, 8); }
        }
}
// BC5 (R, G) of two channels, whole texture
static void put_bc5(const Tex *t, uint8_t *data, const uint8_t *r, const uint8_t *g, int stride_px, int chan_step) {
    uint32_t wb = t->w / 4, gw = (wb * 16 + 63) / 64;
    for (uint32_t by = 0; by < t->h / 4; by++)
        for (uint32_t bx = 0; bx < wb; bx++) {
            uint8_t pr[16], pg[16], *o = data + gob_addr(bx * 16, by, gw, t->bh);
            for (int j = 0; j < 4; j++)
                for (int i = 0; i < 4; i++) {
                    size_t p = ((size_t)(by * 4 + j) * stride_px + bx * 4 + i) * chan_step;
                    pr[j * 4 + i] = r ? r[p] : 255;
                    pg[j * 4 + i] = g[p];
                }
            bc4_encode(pr, o);
            bc4_encode(pg, o + 8);
        }
}

static const struct { const char *name; int fmt; } KNOWN[] = {
    {"RdtIcoCtrl_00^s", 0x1d}, {"RdtIcoPvr_00^s", 0x1d}, {"RdtIcoNews_00_Home^s", 0x1d}, {"RdtIcoHomeVgc^s", 0x1d},
    {"RdtIcoPwrForm^s", 0x1d}, {"RdtIcoShop^s", 0x1d}, {"RdtIcoHomeSplayFrame^s", 0x1d}, {"RdtIcoLR_00^s", 0x1c},
    {"IcoSet_64^t", 0x1e}, {"IcoCtrl_64^t", 0x1e}, {"IcoAlbm_64^t", 0x1e}, {"EntIcoNews_00^s", 0x1d},
    {"IcoGameCard_P_In^w", 0x0b}, {"IcoGameCard_P_Out^w", 0x0b}, {"IcoGameCard_P_InLine^t", 0x1e},
    {"IcoGameCard_P_OutLine^t", 0x1e}, {"IcoGameCard_P_OutDashLine^t", 0x1e}};

bool ns2art_texture(const Ns2Art *A, const char *name, uint8_t *out, size_t on, const char **why) {
    int k = -1;
    for (int i = 0; i < N(KNOWN); i++) if (!strcmp(KNOWN[i].name, name)) k = i;
    if (k < 0) return fail(why, "not a successor texture");
    Tex t;
    if (!tex_find(out, on, name, &t) || (int)(t.fmt >> 8) != KNOWN[k].fmt || t.mips != 1) return fail(why, "template texture");
    uint32_t bpe = KNOWN[k].fmt == 0x0b ? 4 : KNOWN[k].fmt == 0x1d ? 8 : 16, div = KNOWN[k].fmt == 0x0b ? 1 : 4;
    uint32_t wb = (t.w + div - 1) / div, hb = (t.h + div - 1) / div;
    if (t.data + swizzled_size(wb, hb, bpe, t.bh) > on) return fail(why, "template texture");
    uint8_t *d = out + t.data;
    // grid atlases: cell i at ((i % cols) * 64, (i / cols) * 64)
#define CELL(img, i, cols) put_alpha(&t, d, img, C, C, ((i) % (cols)) * C, ((i) / (cols)) * C, false)
    switch (k) {
    case 0: if (t.w != 128 || t.h != 128) break; CELL(A->ctrl0, 0, 2); return true;
    case 1: if (t.w != 256 || t.h != 256) break; CELL(A->pvr0, 0, 4); return true;
    case 2: if (t.w != 256 || t.h != 256) break; CELL(A->news0, 0, 4); CELL(A->news_fin, 14, 4); CELL(A->news_fin, 15, 4); return true;
    case 3: if (t.w != 256 || t.h != 256) break; for (int i = 0; i < 15; i++) CELL(A->vgc[i], i, 4); return true;
    case 4: if (t.w != 256 || t.h != 256) break; for (int i = 0; i < 11; i++) CELL(A->pwr[i], i, 4); return true;
    case 5: if (t.w != 128 || t.h != 256) break; for (int i = 0; i < 6; i++) CELL(A->shop[i], i, 2); return true;
    case 6: if (t.w != 256 || t.h != 512) break; for (int i = 0; i < 23; i++) CELL(A->splay[i], i, 4); return true;
    case 7: if (t.w != 128 || t.h != 112) break; put_alpha(&t, d, A->nso, 128, 112, 0, 0, true); return true;
    case 8: case 9: case 10:
        if (t.w != 64 || t.h != 64) break;
        put_bc5(&t, d, NULL, k == 8 ? A->hdr_set : k == 9 ? A->hdr_ctrl : A->hdr_album, 64, 1);
        return true;
    case 11: {
        if (t.w != 42 || t.h != 83) break;
        uint8_t pad[84 * 44] = {0};
        for (int y = 0; y < 83; y++) memcpy(pad + y * 44, A->ntf + y * 42, 42);
        put_alpha(&t, d, pad, 44, 84, 0, 0, false);
        return true;
    }
    default: {                                               // game cards
        static const int CARD_OF[5] = {0, 1, 2, 3, 4};
        int c = CARD_OF[k - 12];
        if (t.w != A->card_w[c] || t.h != A->card_h[c]) break;
        if (k <= 13) {                                       // RGBA8, block-linear
            uint32_t gw = (t.w * 4 + 63) / 64;
            for (uint32_t y = 0; y < t.h; y++)
                for (uint32_t x = 0; x < t.w; x++) memcpy(d + gob_addr(x * 4, y, gw, t.bh), A->card[c] + ((size_t)y * t.w + x) * 4, 4);
        } else put_bc5(&t, d, A->card[c], A->card[c] + 3, (int)t.w, 4);
        return true;
    }
    }
#undef CELL
    return fail(why, "template texture size");
}
