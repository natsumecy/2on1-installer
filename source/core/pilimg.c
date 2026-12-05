// See pilimg.h. Ported from Pillow 13.0.0 src/libImaging/Resample.c and Geometry.c (HPND licence;
// algorithm re-expressed for 8-bit single-channel images).
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include "pilimg.h"

#define PRECISION_BITS (32 - 8 - 2)

static double box_filter(double x) { return x > -0.5 && x <= 0.5 ? 1.0 : 0.0; }
static double bicubic_filter(double x) {
    const double a = -0.5;
    if (x < 0.0) x = -x;
    if (x < 1.0) return ((a + 2.0) * x - (a + 3.0)) * x * x + 1;
    if (x < 2.0) return (((x - 5) * x + 8) * x - 4) * a;
    return 0.0;
}
static double sinc_filter(double x) { if (x == 0.0) return 1.0; x = x * M_PI; return sin(x) / x; }
static double lanczos_filter(double x) { return -3.0 <= x && x < 3.0 ? sinc_filter(x) * sinc_filter(x / 3) : 0.0; }

typedef struct { double (*f)(double); double support; } Filter;
static const Filter FILTERS[] = {{box_filter, 0.5}, {bicubic_filter, 2.0}, {lanczos_filter, 3.0}};

static uint8_t clip8(int v) { v >>= PRECISION_BITS; return v < 0 ? 0 : v > 255 ? 255 : (uint8_t)v; }

// precompute_coeffs + normalize_coeffs_8bpc
static int coeffs(int in_size, float in0, float in1, int out_size, const Filter *fl, int **boundsp, int **kkp) {
    double scale, filterscale;
    filterscale = scale = (double)(in1 - in0) / out_size;
    if (filterscale < 1.0) filterscale = 1.0;
    double support = fl->support * filterscale;
    int ksize = (int)ceil(support) * 2 + 1;
    double *kk = malloc((size_t)out_size * ksize * sizeof *kk);
    int *bounds = malloc((size_t)out_size * 2 * sizeof *bounds);
    int *ik = malloc((size_t)out_size * ksize * sizeof *ik);
    if (!kk || !bounds || !ik) { free(kk); free(bounds); free(ik); return 0; }
    double inv = 1.0 / filterscale;
    for (int xx = 0; xx < out_size; xx++) {
        double center = in0 + (xx + 0.5) * scale, ww = 0.0;
        int xmin = (int)(center - support + 0.5);
        if (xmin < 0) xmin = 0;
        int xmax = (int)(center + support + 0.5);
        if (xmax > in_size) xmax = in_size;
        xmax -= xmin;
        double *k = &kk[(size_t)xx * ksize];
        int x;
        for (x = 0; x < xmax; x++) { double w = fl->f((x + xmin - center + 0.5) * inv); k[x] = w; ww += w; }
        if (ww != 0.0) for (x = 0; x < xmax; x++) k[x] /= ww;
        for (; x < ksize; x++) k[x] = 0;
        bounds[xx * 2] = xmin;
        bounds[xx * 2 + 1] = xmax;
    }
    for (size_t i = 0; i < (size_t)out_size * ksize; i++)
        ik[i] = kk[i] < 0 ? (int)(-0.5 + kk[i] * (1 << PRECISION_BITS)) : (int)(0.5 + kk[i] * (1 << PRECISION_BITS));
    free(kk);
    *boundsp = bounds; *kkp = ik;
    return ksize;
}

bool pil_resize(const uint8_t *in, int iw, int ih, int ow, int oh, int filter, const double *box,
                int wx0, int wy0, int wx1, int wy1, uint8_t *out) {
    const Filter *fl = &FILTERS[filter];
    float b[4] = {0, 0, (float)iw, (float)ih};
    if (box) for (int i = 0; i < 4; i++) b[i] = (float)box[i];
    int need_h = ow != iw || b[0] || b[2] != ow;
    int need_v = oh != ih || b[1] || b[3] != oh;
    int hfirst = !((ih - oh) > 0 && (ih - oh) > (iw - ow) * 2);
    int *bv = NULL, *kv = NULL, *bh = NULL, *kh = NULL, ksv = 0, ksh = 0;
    bool ok = false;
    uint8_t *tmp = NULL;
    int ww = wx1 - wx0, wh = wy1 - wy0;
    if ((need_h && hfirst) || need_v) { if (!(ksv = coeffs(ih, b[1], b[3], oh, fl, &bv, &kv))) goto done; }
    if (need_h) { if (!(ksh = coeffs(iw, b[0], b[2], ow, fl, &bh, &kh))) goto done; }
    if (hfirst) {
        // horizontal pass on the source rows the vertical pass reads (only the window's columns)
        int r0 = 0, r1 = ih;
        if (need_v) {
            r0 = ih; r1 = 0;
            for (int y = wy0; y < wy1; y++) {
                if (bv[2 * y] < r0) r0 = bv[2 * y];
                if (bv[2 * y] + bv[2 * y + 1] > r1) r1 = bv[2 * y] + bv[2 * y + 1];
            }
            if (r1 < r0) r1 = r0;
        } else { r0 = wy0; r1 = wy1; }
        int th = r1 - r0;
        tmp = malloc((size_t)(ww ? ww : 1) * (th ? th : 1));
        if (!tmp) goto done;
        for (int y = 0; y < th; y++)
            for (int x = 0; x < ww; x++) {
                if (!need_h) { tmp[(size_t)y * ww + x] = in[(size_t)(y + r0) * iw + x + wx0]; continue; }
                int xx = x + wx0, xmin = bh[2 * xx], xmax = bh[2 * xx + 1];
                const int *k = &kh[(size_t)xx * ksh];
                int ss = 1 << (PRECISION_BITS - 1);
                const uint8_t *line = in + (size_t)(y + r0) * iw;
                for (int i = 0; i < xmax; i++) ss += line[i + xmin] * k[i];
                tmp[(size_t)y * ww + x] = clip8(ss);
            }
        for (int y = 0; y < wh; y++)
            for (int x = 0; x < ww; x++) {
                if (!need_v) { out[(size_t)y * ww + x] = tmp[(size_t)y * ww + x]; continue; }
                int yy = y + wy0, ymin = bv[2 * yy] - r0, ymax = bv[2 * yy + 1];
                const int *k = &kv[(size_t)yy * ksv];
                int ss = 1 << (PRECISION_BITS - 1);
                for (int i = 0; i < ymax; i++) ss += tmp[(size_t)(i + ymin) * ww + x] * k[i];
                out[(size_t)y * ww + x] = clip8(ss);
            }
    } else {
        // vertical first (all source columns the horizontal pass reads), then horizontal
        int c0 = 0, c1 = iw;
        if (need_h) {
            c0 = iw; c1 = 0;
            for (int x = wx0; x < wx1; x++) {
                if (bh[2 * x] < c0) c0 = bh[2 * x];
                if (bh[2 * x] + bh[2 * x + 1] > c1) c1 = bh[2 * x] + bh[2 * x + 1];
            }
            if (c1 < c0) c1 = c0;
        } else { c0 = wx0; c1 = wx1; }
        int tw = c1 - c0;
        tmp = malloc((size_t)(tw ? tw : 1) * (wh ? wh : 1));
        if (!tmp) goto done;
        for (int y = 0; y < wh; y++)
            for (int x = 0; x < tw; x++) {
                int yy = y + wy0;
                if (!need_v) { tmp[(size_t)y * tw + x] = in[(size_t)yy * iw + x + c0]; continue; }
                int ymin = bv[2 * yy], ymax = bv[2 * yy + 1];
                const int *k = &kv[(size_t)yy * ksv];
                int ss = 1 << (PRECISION_BITS - 1);
                for (int i = 0; i < ymax; i++) ss += in[(size_t)(i + ymin) * iw + x + c0] * k[i];
                tmp[(size_t)y * tw + x] = clip8(ss);
            }
        for (int y = 0; y < wh; y++)
            for (int x = 0; x < ww; x++) {
                if (!need_h) { out[(size_t)y * ww + x] = tmp[(size_t)y * tw + x + wx0 - c0]; continue; }
                int xx = x + wx0, xmin = bh[2 * xx] - c0, xmax = bh[2 * xx + 1];
                const int *k = &kh[(size_t)xx * ksh];
                int ss = 1 << (PRECISION_BITS - 1);
                for (int i = 0; i < xmax; i++) ss += tmp[(size_t)y * tw + i + xmin] * k[i];
                out[(size_t)y * ww + x] = clip8(ss);
            }
    }
    ok = true;
done:
    free(bv); free(kv); free(bh); free(kh); free(tmp);
    return ok;
}

#define XCLIP(x) ((x) < 0 ? 0 : (x) < iw ? (x) : iw - 1)
#define BICUBIC(v, v1, v2, v3, v4, d) do { double p1 = v2, p2 = -(v1) + (v3), p3 = 2 * ((v1) - (v2)) + (v3) - (v4), \
    p4 = -(v1) + (v2) - (v3) + (v4); v = p1 + (d) * (p2 + (d) * (p3 + (d) * p4)); } while (0)
#define FLOOR(v) ((v) < 0.0 ? (int)floor(v) : (int)(v))

void pil_affine_bicubic(const uint8_t *in, int iw, int ih, int ow, int oh, const double m[6], uint8_t *out) {
    for (int y = 0; y < oh; y++)
        for (int x = 0; x < ow; x++) {
            double xi = x + 0.5, yi = y + 0.5;
            double xin = m[0] * xi + m[1] * yi + m[2];
            double yin = m[3] * xi + m[4] * yi + m[5];
            uint8_t *o = &out[(size_t)y * ow + x];
            if (xin < 0.0 || xin >= iw || yin < 0.0 || yin >= ih) { *o = 0; continue; }
            xin -= 0.5; yin -= 0.5;
            int xf = FLOOR(xin), yf = FLOOR(yin);
            double dx = xin - xf, dy = yin - yf;
            xf--; yf--;
            int x0 = XCLIP(xf), x1 = XCLIP(xf + 1), x2 = XCLIP(xf + 2), x3 = XCLIP(xf + 3);
            int yc = yf < 0 ? 0 : yf < ih ? yf : ih - 1;
            const uint8_t *r = in + (size_t)yc * iw;
            double v1, v2, v3, v4;
            BICUBIC(v1, (double)r[x0], (double)r[x1], (double)r[x2], (double)r[x3], dx);
            if (yf + 1 >= 0 && yf + 1 < ih) { r = in + (size_t)(yf + 1) * iw; BICUBIC(v2, (double)r[x0], (double)r[x1], (double)r[x2], (double)r[x3], dx); } else v2 = v1;
            if (yf + 2 >= 0 && yf + 2 < ih) { r = in + (size_t)(yf + 2) * iw; BICUBIC(v3, (double)r[x0], (double)r[x1], (double)r[x2], (double)r[x3], dx); } else v3 = v2;
            if (yf + 3 >= 0 && yf + 3 < ih) { r = in + (size_t)(yf + 3) * iw; BICUBIC(v4, (double)r[x0], (double)r[x1], (double)r[x2], (double)r[x3], dx); } else v4 = v3;
            BICUBIC(v1, v1, v2, v3, v4, dy);
            *o = v1 <= 0.0 ? 0 : v1 >= 255.0 ? 255 : (uint8_t)v1;
        }
}

void pil_crop(const uint8_t *in, int iw, int ih, int x0, int y0, int x1, int y1, uint8_t *out) {
    int w = x1 - x0;
    for (int y = y0; y < y1; y++)
        for (int x = x0; x < x1; x++)
            out[(size_t)(y - y0) * w + (x - x0)] = x >= 0 && x < iw && y >= 0 && y < ih ? in[(size_t)y * iw + x] : 0;
}
