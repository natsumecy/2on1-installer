// OpenPak icons on the 2on1 HOME menu (see openpak.h).
//
// qlaunch_brand.bin, version 3: "OPQB", u32 version, u32 flags, u32 CRC-32 of the rest; then the
// eShop icon (left half of a mirrored 40x40 picture, 20x40 BC4) and the Community icon (40x40 BC1,
// on a dark navy ground). Both block-linear with a block height of one GOB.
#include <stdlib.h>
#include <string.h>
#include <zlib.h>
#include "openpak.h"
#include "sarc.h"
#include "tex.h"
#include "yaz0.h"

enum { BRAND_SIZE = 49372, SHOP_OFF = 16, SHOP_SIZE = 1024, HUB_OFF = SHOP_OFF + SHOP_SIZE, HUB_SIZE = 2048,
       HAS_SHOP = 1, HAS_HUB = 2, FMT_BC3 = 0x1c, FMT_BC4 = 0x1d };

typedef struct { uint8_t a[40 * 40]; } Icon;

static void read_shop(const uint8_t *src, Icon *ic) {
    uint8_t lin[5 * 10 * 8], half[20 * 40];
    deswizzle(src, SHOP_SIZE, lin, 5, 10, 8, 1);
    bc4_decode_image(lin, 20, 40, half);
    for (int y = 0; y < 40; y++)
        for (int x = 0; x < 20; x++) ic->a[y * 40 + x] = ic->a[y * 40 + 39 - x] = half[y * 20 + x];
}

// The emblem as a one-colour mask: how far a pixel is from the navy ground.
static void read_hub(const uint8_t *src, Icon *ic) {
    uint8_t lin[10 * 10 * 8], rgb[16][3];
    deswizzle(src, HUB_SIZE, lin, 10, 10, 8, 1);
    for (int b = 0; b < 100; b++) {
        bc1_decode_block(lin + 8 * b, rgb);
        for (int p = 0; p < 16; p++) {
            int dr = abs(rgb[p][0] - 0x10), dg = abs(rgb[p][1] - 0x28), db = abs(rgb[p][2] - 0x3a);
            int d = dr > dg ? dr : dg;
            if (db > d) d = db;
            d = d < 12 ? 0 : d * 255 / 160;
            ic->a[(b / 10 * 4 + p / 4) * 40 + b % 10 * 4 + p % 4] = d > 255 ? 255 : d;
        }
    }
}

// Scale the drawn part of ic to fit a box of bw x bh, centred in the w x h area at out (bilinear).
static void place(const Icon *ic, uint8_t *out, int stride, int w, int h, float bw, float bh) {
    int x0 = 40, y0 = 40, x1 = 0, y1 = 0;
    for (int y = 0; y < 40; y++)
        for (int x = 0; x < 40; x++)
            if (ic->a[y * 40 + x] > 32) {
                if (x < x0) x0 = x;
                if (x >= x1) x1 = x + 1;
                if (y < y0) y0 = y;
                if (y >= y1) y1 = y + 1;
            }
    if (x1 <= x0 || y1 <= y0) return;
    float s = bw / (x1 - x0), sy = bh / (y1 - y0);
    if (sy < s) s = sy;
    float cx = (x0 + x1) / 2.0f, cy = (y0 + y1) / 2.0f;
    for (int y = 0; y < h; y++)
        for (int x = 0; x < w; x++) {
            float u = (x + 0.5f - w / 2.0f) / s + cx - 0.5f, v = (y + 0.5f - h / 2.0f) / s + cy - 0.5f;
            int iu = (int)(u + 40) - 40, iv = (int)(v + 40) - 40;
            float fu = u - iu, fv = v - iv, sum = 0;
            for (int k = 0; k < 4; k++) {
                int px = iu + (k & 1), py = iv + (k >> 1);
                if (px < 0 || py < 0 || px >= 40 || py >= 40) continue;
                sum += ic->a[py * 40 + px] * ((k & 1) ? fu : 1 - fu) * ((k >> 1) ? fv : 1 - fv);
            }
            out[y * stride + x] = (uint8_t)(sum + 0.5f);
        }
}

// Write mask a (t->w x t->h) into texture t as alpha; BC3 gets white colour. The size stays.
static bool write_alpha(uint8_t *bntx, const Tex *t, const uint8_t *a) {
    static const uint8_t white[8] = {0xff, 0xff, 0xff, 0xff, 0, 0, 0, 0};
    int fmt = t->fmt >> 8;
    if (fmt != FMT_BC3 && fmt != FMT_BC4) return false;
    uint32_t bpe = fmt == FMT_BC3 ? 16 : 8, wb = (t->w + 3) / 4, hb = (t->h + 3) / 4, bh = t->bh;
    while (bh > 1 && (bh / 2) * 8 >= hb) bh /= 2;          // the console lowers it for small textures
    uint32_t gw = (wb * bpe + 63) / 64;
    for (uint32_t y = 0; y < hb; y++)
        for (uint32_t x = 0; x < wb; x++)
            if (gob_addr(x * bpe, y, gw, bh) + bpe > t->size) return false;
    for (uint32_t y = 0; y < hb; y++)
        for (uint32_t x = 0; x < wb; x++) {
            uint8_t px[16], *dst = bntx + t->data + gob_addr(x * bpe, y, gw, bh);
            for (int p = 0; p < 16; p++) {
                uint32_t ix = x * 4 + p % 4, iy = y * 4 + p / 4;
                px[p] = ix < t->w && iy < t->h ? a[iy * t->w + ix] : 0;
            }
            bc4_encode(px, dst);
            if (fmt == FMT_BC3) memcpy(dst + 8, white, 8);
        }
    return true;
}

static bool draw_shop(uint8_t *bntx, size_t n, const Icon *ic) {
    Tex t;
    if (!tex_find(bntx, n, "RdtIcoShop^s", &t) || t.w > 256 || t.h > 256) return false;
    uint8_t *a = calloc(t.w, t.h);
    if (!a) return false;
    bool ok = true;
    if (t.w == 128 && t.h == 256)                          // 2on1: six animation frames of 64x56
        for (int i = 0; i < 6; i++) place(ic, a + i / 2 * 64 * 128 + i % 2 * 64, 128, 64, 56, 44, 44);
    else if (t.w == 64 && t.h == 56) place(ic, a, 64, 64, 56, 44, 44);
    else if (t.w == 20 && t.h == 40)                       // stock: the left half, mirrored by the layout
        for (int y = 0; y < 40; y++) memcpy(a + y * 20, ic->a + y * 40, 20);
    else ok = false;
    ok = ok && write_alpha(bntx, &t, a);
    free(a);
    return ok;
}

static bool draw_hub(uint8_t *bntx, size_t n, const Icon *ic) {
    Tex t;
    if (!tex_find(bntx, n, "RdtIcoLR_00^s", &t) || t.w < 16 || t.h < 16 || t.w > 256 || t.h > 256) return false;
    uint8_t *a = calloc(t.w, t.h);
    if (!a) return false;
    float box = t.w >= 128 ? 84 : t.w * 0.75f;             // 2on1 draws this mark 84 wide in 128x112
    place(ic, a, t.w, t.w, t.h, box, t.h * 0.75f);
    bool ok = write_alpha(bntx, &t, a);
    free(a);
    return ok;
}

bool openpak_brand_home(const uint8_t *brand, size_t brand_n, uint8_t **szs, size_t *szs_n) {
    if (!brand || brand_n != BRAND_SIZE || memcmp(brand, "OPQB", 4) || rd32le(brand + 4) != 3 ||
        crc32(0, brand + 16, BRAND_SIZE - 16) != rd32le(brand + 12)) return false;
    uint32_t flags = rd32le(brand + 8);
    if (*szs_n < 16 || memcmp(*szs, "Yaz0", 4)) return false;
    Buf raw = {0}, out = {0};
    Sarc s = {0};
    bool ok = yaz0_decompress(*szs, *szs_n, &raw) && sarc_open(&s, raw.p, raw.n);
    int k = ok ? sarc_find(&s, "timg/__Combined.bntx") : -1;
    ok = k >= 0;
    if (ok) {
        uint8_t *bntx = raw.p + s.e[k].start;              // changed in place: no size changes
        size_t n = s.e[k].end - s.e[k].start;
        Icon ic;
        bool any = false;
        if (flags & HAS_SHOP) { read_shop(brand + SHOP_OFF, &ic); any |= draw_shop(bntx, n, &ic); }
        if (flags & HAS_HUB) { read_hub(brand + HUB_OFF, &ic); any |= draw_hub(bntx, n, &ic); }
        ok = any && yaz0_compress(raw.p, raw.n, *szs, &out);
    }
    sarc_close(&s);
    buf_free(&raw);
    if (!ok) { buf_free(&out); return false; }
    free(*szs);
    *szs = out.p;
    *szs_n = out.n;
    return true;
}
