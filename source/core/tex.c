// BNTX texture lookup, NS1 GOB swizzle and BC1/BC4 codecs, ported from twoonone/formats.
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include "tex.h"

static uint64_t rd64le(const uint8_t *p) { return rd32le(p) | (uint64_t)rd32le(p + 4) << 32; }

bool tex_find(const uint8_t *b, size_t n, const char *name, Tex *t) {
    if (n < 0x40 || memcmp(b, "BNTX", 4)) return false;
    uint32_t count = rd32le(b + 0x24);
    uint64_t arr = rd64le(b + 0x28);
    size_t nl = strlen(name);
    for (uint32_t i = 0; i < count; i++) {
        if (arr + 8 * i + 8 > n) return false;
        uint64_t o = rd64le(b + arr + 8 * i);
        if (o + 0x78 > n) return false;
        uint64_t nm = rd64le(b + o + 0x60);
        if (nm + 2 > n || rd16le(b + nm) != nl || nm + 2 + nl > n || memcmp(b + nm + 2, name, nl)) continue;
        t->brti = (uint32_t)o;
        t->mips = rd16le(b + o + 0x16);
        t->fmt = rd32le(b + o + 0x1c);
        t->w = rd32le(b + o + 0x24);
        t->h = rd32le(b + o + 0x28);
        t->layout = rd32le(b + o + 0x34);
        t->size = rd32le(b + o + 0x50);
        t->comp = rd32le(b + o + 0x58);
        t->data = rd64le(b + rd64le(b + o + 0x70));
        t->bh = 1u << (t->layout & 7);
        return t->data + t->size <= n;
    }
    return false;
}

size_t gob_addr(uint32_t x, uint32_t y, uint32_t gw, uint32_t bh) {
    size_t a = (size_t)(y / (8 * bh)) * 512 * bh * gw + (x / 64) * 512 * bh + ((y % (8 * bh)) / 8) * 512;
    return a + ((x % 64) / 32) * 256 + ((y % 8) / 2) * 64 + ((x % 32) / 16) * 32 + (y % 2) * 16 + (x % 16);
}

void deswizzle(const uint8_t *src, size_t n, uint8_t *dst, uint32_t wb, uint32_t hb, uint32_t bpe, uint32_t bh) {
    uint32_t gw = (wb * bpe + 63) / 64;
    memset(dst, 0, (size_t)wb * hb * bpe);
    for (uint32_t y = 0; y < hb; y++)
        for (uint32_t x = 0; x < wb; x++) {
            size_t a = gob_addr(x * bpe, y, gw, bh);
            if (a + bpe <= n) memcpy(dst + ((size_t)y * wb + x) * bpe, src + a, bpe);
        }
}

size_t swizzled_size(uint32_t wb, uint32_t hb, uint32_t bpe, uint32_t bh) {
    uint32_t gw = (wb * bpe + 63) / 64, rows = (hb + 8 * bh - 1) / (8 * bh);
    return (size_t)gw * rows * bh * 512;
}

void swizzle(const uint8_t *lin, uint8_t *dst, uint32_t wb, uint32_t hb, uint32_t bpe, uint32_t bh) {
    uint32_t gw = (wb * bpe + 63) / 64;
    memset(dst, 0, swizzled_size(wb, hb, bpe, bh));
    for (uint32_t y = 0; y < hb; y++)
        for (uint32_t x = 0; x < wb; x++)
            memcpy(dst + gob_addr(x * bpe, y, gw, bh), lin + ((size_t)y * wb + x) * bpe, bpe);
}

void bc4_encode(const uint8_t px[16], uint8_t out[8]) {
    int mx = 0, mn = 255;
    for (int i = 0; i < 16; i++) { if (px[i] > mx) mx = px[i]; if (px[i] < mn) mn = px[i]; }
    memset(out, 0, 8);
    out[0] = mx; out[1] = mn;
    if (mx == mn) return;
    int pal[8] = {mx, mn};
    for (int k = 1; k < 7; k++) pal[k + 1] = ((7 - k) * mx + k * mn) / 7;
    uint64_t bits = 0;
    for (int p = 0; p < 16; p++) {
        int best = 0, bd = 1 << 30;
        for (int i = 0; i < 8; i++) { int d = abs(pal[i] - px[p]); if (d < bd) { bd = d; best = i; } }
        bits |= (uint64_t)best << (3 * p);
    }
    for (int i = 0; i < 6; i++) out[2 + i] = bits >> (8 * i);
}

void bc4_decode_block(const uint8_t in[8], uint8_t px[16]) {
    int a0 = in[0], a1 = in[1], pal[8] = {a0, a1};
    if (a0 > a1) for (int i = 1; i < 7; i++) pal[i + 1] = ((7 - i) * a0 + i * a1) / 7;
    else { for (int i = 1; i < 5; i++) pal[i + 1] = ((5 - i) * a0 + i * a1) / 5; pal[6] = 0; pal[7] = 255; }
    uint64_t bits = 0;
    for (int i = 0; i < 6; i++) bits |= (uint64_t)in[2 + i] << (8 * i);
    for (int p = 0; p < 16; p++) px[p] = pal[(bits >> (3 * p)) & 7];
}

void bc4_decode_image(const uint8_t *lin, uint32_t w, uint32_t h, uint8_t *out) {
    uint8_t px[16];
    for (uint32_t by = 0; by < h / 4; by++)
        for (uint32_t bx = 0; bx < w / 4; bx++, lin += 8) {
            bc4_decode_block(lin, px);
            for (int p = 0; p < 16; p++) out[(by * 4 + p / 4) * w + bx * 4 + p % 4] = px[p];
        }
}

void bc5_decode_image(const uint8_t *lin, uint32_t w, uint32_t h, uint8_t *r, uint8_t *g) {
    uint8_t px[16];
    for (uint32_t by = 0; by < h / 4; by++)
        for (uint32_t bx = 0; bx < w / 4; bx++, lin += 16) {
            bc4_decode_block(lin, px);
            for (int p = 0; p < 16; p++) r[(by * 4 + p / 4) * w + bx * 4 + p % 4] = px[p];
            bc4_decode_block(lin + 8, px);
            for (int p = 0; p < 16; p++) g[(by * 4 + p / 4) * w + bx * 4 + p % 4] = px[p];
        }
}

// ---- BC1 ----
static void from565(uint16_t v, double e[3]) {   // encoder's palette expansion (texcodec._from565)
    e[0] = (v >> 11 & 31) * 255 / 31; e[1] = (v >> 5 & 63) * 255 / 63; e[2] = (v & 31) * 255 / 31;
}
static uint16_t to565(const double c[3]) {
    int r = (int)rint(c[0]), g = (int)rint(c[1]), b = (int)rint(c[2]);
    return ((r * 31 + 127) / 255) << 11 | ((g * 63 + 127) / 255) << 5 | ((b * 31 + 127) / 255);
}

// Eigenvector of the largest eigenvalue of a symmetric 3x3 matrix (cyclic Jacobi).
static void principal_axis(double a[3][3], double v[3]) {
    double V[3][3] = {{1, 0, 0}, {0, 1, 0}, {0, 0, 1}};
    for (int sweep = 0; sweep < 50; sweep++) {
        double off = fabs(a[0][1]) + fabs(a[0][2]) + fabs(a[1][2]);
        if (off < 1e-300) break;
        for (int p = 0; p < 2; p++)
            for (int q = p + 1; q < 3; q++) {
                if (a[p][q] == 0) continue;
                double th = (a[q][q] - a[p][p]) / (2 * a[p][q]);
                double t = (th >= 0 ? 1 : -1) / (fabs(th) + sqrt(th * th + 1));
                double c = 1 / sqrt(t * t + 1), s = t * c;
                for (int k = 0; k < 3; k++) {          // A = J^T A J
                    double akp = a[k][p], akq = a[k][q];
                    a[k][p] = c * akp - s * akq; a[k][q] = s * akp + c * akq;
                }
                for (int k = 0; k < 3; k++) {
                    double apk = a[p][k], aqk = a[q][k];
                    a[p][k] = c * apk - s * aqk; a[q][k] = s * apk + c * aqk;
                }
                for (int k = 0; k < 3; k++) {
                    double vkp = V[k][p], vkq = V[k][q];
                    V[k][p] = c * vkp - s * vkq; V[k][q] = s * vkp + c * vkq;
                }
            }
    }
    int m = 0;
    for (int i = 1; i < 3; i++) if (a[i][i] > a[m][m]) m = i;
    for (int k = 0; k < 3; k++) v[k] = V[k][m];
}

void bc1_encode(const uint8_t rgb[16][3], uint8_t out[8]) {
    double p[16][3], mean[3] = {0, 0, 0};
    for (int i = 0; i < 16; i++) for (int k = 0; k < 3; k++) { p[i][k] = rgb[i][k]; mean[k] += p[i][k]; }
    for (int k = 0; k < 3; k++) mean[k] /= 16;
    double all = 0, var = 0;
    for (int i = 0; i < 16; i++) for (int k = 0; k < 3; k++) all += p[i][k];
    all /= 48;
    for (int i = 0; i < 16; i++) for (int k = 0; k < 3; k++) var += (p[i][k] - all) * (p[i][k] - all);
    double cov[3][3] = {{0}};
    bool any = false;
    if (var > 0)
        for (int a = 0; a < 3; a++) for (int b = 0; b < 3; b++) {
            double s = 0;
            for (int i = 0; i < 16; i++) s += (p[i][a] - mean[a]) * (p[i][b] - mean[b]);
            cov[a][b] = s / 15;
            if (cov[a][b] != 0) any = true;
        }
    double axis[3];
    if (any) principal_axis(cov, axis);
    else axis[0] = axis[1] = axis[2] = 1 / sqrt(3.0);
    int hi = 0, lo = 0;
    double tmax = -INFINITY, tmin = INFINITY;
    for (int i = 0; i < 16; i++) {
        double t = (p[i][0] - mean[0]) * axis[0] + (p[i][1] - mean[1]) * axis[1] + (p[i][2] - mean[2]) * axis[2];
        if (t > tmax) { tmax = t; hi = i; }
        if (t < tmin) { tmin = t; lo = i; }
    }
    uint16_t c0 = to565(p[hi]), c1 = to565(p[lo]);
    if (c0 < c1) { uint16_t x = c0; c0 = c1; c1 = x; }
    out[0] = c0; out[1] = c0 >> 8; out[2] = c1; out[3] = c1 >> 8;
    uint32_t bits = 0;
    if (c0 != c1) {
        double pal[4][3], e0[3], e1[3];
        from565(c0, e0); from565(c1, e1);
        for (int k = 0; k < 3; k++) {
            pal[0][k] = e0[k]; pal[1][k] = e1[k];
            pal[2][k] = (2 * e0[k] + e1[k]) / 3; pal[3][k] = (e0[k] + 2 * e1[k]) / 3;
        }
        for (int i = 0; i < 16; i++) {
            int best = 0;
            double bd = INFINITY;
            for (int j = 0; j < 4; j++) {
                double dx = p[i][0] - pal[j][0], dy = p[i][1] - pal[j][1], dz = p[i][2] - pal[j][2];
                double d = dx * dx + dy * dy + dz * dz;
                if (d < bd) { bd = d; best = j; }
            }
            bits |= (uint32_t)best << (2 * i);
        }
    }
    for (int i = 0; i < 4; i++) out[4 + i] = bits >> (8 * i);
}

void bc1_decode_block(const uint8_t in[8], uint8_t rgb[16][3]) {
    uint16_t c0 = in[0] | in[1] << 8, c1 = in[2] | in[3] << 8;
    int pal[4][3];
    int e[2][3];
    for (int k = 0; k < 2; k++) {
        uint16_t c = k ? c1 : c0;
        int r = c >> 11 & 31, g = c >> 5 & 63, b = c & 31;
        e[k][0] = r << 3 | r >> 2; e[k][1] = g << 2 | g >> 4; e[k][2] = b << 3 | b >> 2;
    }
    for (int k = 0; k < 3; k++) {
        pal[0][k] = e[0][k]; pal[1][k] = e[1][k];
        if (c0 > c1) { pal[2][k] = (2 * e[0][k] + e[1][k]) / 3; pal[3][k] = (e[0][k] + 2 * e[1][k]) / 3; }
        else { pal[2][k] = (e[0][k] + e[1][k]) / 2; pal[3][k] = 0; }
    }
    uint32_t bits = in[4] | in[5] << 8 | in[6] << 16 | (uint32_t)in[7] << 24;
    for (int i = 0; i < 16; i++) { int j = bits >> (2 * i) & 3; for (int k = 0; k < 3; k++) rgb[i][k] = pal[j][k]; }
}
