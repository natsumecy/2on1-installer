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

// a: the shape (mask), rgb: its colours (Community only).
typedef struct { uint8_t a[40 * 40], rgb[3][40 * 40]; } Icon;

// OpenPak's colours: teal mark on a navy circle.
static const uint8_t TEAL[3] = {0x53, 0xd3, 0xc4}, NAVY[3] = {0x10, 0x28, 0x3a}, WHITE[3] = {0xff, 0xff, 0xff},
                     BLACK[3] = {0, 0, 0};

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
            int at = (b / 10 * 4 + p / 4) * 40 + b % 10 * 4 + p % 4;
            ic->a[at] = d > 255 ? 255 : d;
            for (int c = 0; c < 3; c++) ic->rgb[c][at] = rgb[p][c];
        }
    }
}

// Scale the drawn part of ic to fit a box of bw x bh, centred in the w x h area at out (bilinear).
static void place(const Icon *ic, const uint8_t *plane, uint8_t *out, int stride, int w, int h, float bw, float bh) {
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
                sum += plane[py * 40 + px] * ((k & 1) ? fu : 1 - fu) * ((k >> 1) ? fv : 1 - fv);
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
        for (int i = 0; i < 6; i++) place(ic, ic->a, a + i / 2 * 64 * 128 + i % 2 * 64, 128, 64, 56, 44, 44);
    else if (t.w == 64 && t.h == 56) place(ic, ic->a, a, 64, 64, 56, 44, 44);
    else if (t.w == 20 && t.h == 40)                       // stock: the left half, mirrored by the layout
        for (int y = 0; y < 40; y++) memcpy(a + y * 20, ic->a + y * 40, 20);
    else ok = false;
    ok = ok && write_alpha(bntx, &t, a);
    free(a);
    return ok;
}

// ---- layouts ----
// 2on1 tints the buttons through the system palette (usd1 C_W ...) and vertex colours. For the two
// OpenPak buttons the palette is unbound and the colour set directly.

static bool section(const uint8_t *d, size_t n, size_t pos, uint32_t *size) {
    if (pos + 8 > n) return false;
    *size = rd32le(d + pos + 4);
    return *size >= 8 && *size <= n - pos;
}

static void unbind(uint8_t *usd, uint32_t size) {
    if (size < 12) return;
    uint32_t count = rd16le(usd + 8);
    for (uint32_t i = 0; i < count && 12 + 12 * (i + 1) <= size; i++) {
        uint32_t e = 12 + 12 * i, o = e + rd32le(usd + e);
        if (o >= size || !memchr(usd + o, 0, size - o)) continue;
        const char *k = (const char *)usd + o;
        if (!strcmp(k, "C_W") || !strcmp(k, "C_B") || !strcmp(k, "C_Id") || !strcmp(k, "C_TI")) usd[o] = 'X';
    }
}

// The pic1 pane called name, or NULL.
static uint8_t *find_pic(uint8_t *d, size_t n, const char *name, uint32_t *size) {
    if (n < 0x14 || memcmp(d, "FLYT", 4)) return NULL;
    for (size_t pos = rd16le(d + 6); section(d, n, pos, size); pos += *size)
        if (!memcmp(d + pos, "pic1", 4) && *size >= 8 + 96 && !strncmp((char *)d + pos + 12, name, 24)) return d + pos;
    return NULL;
}

// Colour pane name: vertex colours, its material's black and white colour, no palette. Alphas stay.
static void paint(uint8_t *d, size_t n, const char *name, const uint8_t *vtx, const uint8_t *black,
                  const uint8_t *white) {
    uint32_t size, msize;
    uint8_t *p = find_pic(d, n, name, &size);
    if (!p) return;
    for (int v = 0; v < 4; v++) memcpy(p + 8 + 76 + 4 * v, vtx, 3);
    uint32_t mi = rd16le(p + 8 + 92);
    for (size_t pos = rd16le(d + 6); section(d, n, pos, &msize); pos += msize) {
        uint8_t *m = d + pos;
        if (memcmp(m, "mat1", 4) || msize < 12 || mi >= rd16le(m + 8) || 12 + 4 * (mi + 1) > msize) continue;
        uint32_t o = rd32le(m + 12 + 4 * mi);
        if (o > msize || msize - o < 44) continue;
        memcpy(m + o + 36, black, 3);
        memcpy(m + o + 40, white, 3);
    }
    size_t next = (size_t)(p - d) + size;
    uint32_t usize;
    if (section(d, n, next, &usize) && !memcmp(d + next, "usd1", 4)) unbind(d + next, usize);
}

// The file name in the archive, changed in place.
static uint8_t *member(const Sarc *s, uint8_t *raw, const char *name, size_t *n) {
    int k = sarc_find(s, name);
    if (k < 0) return NULL;
    *n = s->e[k].end - s->e[k].start;
    return raw + s->e[k].start;
}

// ---- Community ----

// The mark in full colour. A BC3 texture keeps its format: colours plus the mask as alpha. A stock
// BC4 40x40 texture becomes BC1 (same size), which is OpenPak's own picture, ground included; that
// only fits a pane small enough to stay inside the circle (small_pane).
// Returns HUB_COLOUR, HUB_MASK (a one-colour texture that cannot take the colours) or 0.
enum { HUB_MASK = 1, HUB_COLOUR = 2 };
static int draw_hub(uint8_t *bntx, size_t n, const uint8_t *src, bool small_pane) {
    Tex t;
    if (!tex_find(bntx, n, "RdtIcoLR_00^s", &t) || t.w < 16 || t.h < 16 || t.w > 256 || t.h > 256) return 0;
    if ((t.fmt >> 8) == FMT_BC4) {
        if (t.w != 40 || t.h != 40 || t.size < HUB_SIZE || !small_pane) {
            Icon mono;
            read_hub(src, &mono);
            uint8_t *m = calloc(t.w, t.h);
            if (!m) return 0;
            place(&mono, mono.a, m, t.w, t.w, t.h, t.w * 0.75f, t.h * 0.75f);
            bool drawn = write_alpha(bntx, &t, m);
            free(m);
            return drawn ? HUB_MASK : 0;
        }
        memcpy(bntx + t.data, src, HUB_SIZE);
        wr32le(bntx + t.brti + 0x1c, 0x1a01);
        wr32le(bntx + t.brti + 0x34, t.layout & ~7u);
        wr32le(bntx + t.brti + 0x58, 0x05040302);
        return HUB_COLOUR;
    }
    if ((t.fmt >> 8) != FMT_BC3) return 0;
    Icon ic;
    read_hub(src, &ic);
    uint8_t *a = calloc(4, (size_t)t.w * t.h);             // mask, red, green, blue
    if (!a) return 0;
    size_t px = (size_t)t.w * t.h;
    float box = t.w >= 128 ? 84 : t.w * 0.75f;             // 2on1 draws this mark 84 wide in 128x112
    for (int c = 0; c < 4; c++)
        place(&ic, c ? ic.rgb[c - 1] : ic.a, a + c * px, t.w, t.w, t.h, box, t.h * 0.75f);
    bool ok = write_alpha(bntx, &t, a);
    uint32_t wb = (t.w + 3) / 4, hb = (t.h + 3) / 4, bh = t.bh;
    while (bh > 1 && (bh / 2) * 8 >= hb) bh /= 2;
    for (uint32_t y = 0; ok && y < hb; y++)
        for (uint32_t x = 0; x < wb; x++) {
            uint8_t rgb[16][3];
            for (int p = 0; p < 16; p++) {
                uint32_t ix = x * 4 + p % 4, iy = y * 4 + p / 4;
                bool in = ix < t.w && iy < t.h && a[iy * t.w + ix];
                // edge pixels are already blended with the navy ground: take their mark colour
                const uint8_t *mark = in && a[px + iy * t.w + ix] > 0x90 ? WHITE : TEAL;
                memcpy(rgb[p], mark, 3);
            }
            bc1_encode((const uint8_t (*)[3])rgb, bntx + t.data + gob_addr(x * 16, y, (wb * 16 + 63) / 64, bh) + 8);
        }
    if (ok) wr32le(bntx + t.brti + 0x58, 0x05040302);
    free(a);
    return ok ? HUB_COLOUR : 0;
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
        size_t n = s.e[k].end - s.e[k].start, sn = 0, hn = 0;
        uint8_t *shop = member(&s, raw.p, "blyt/RdtBtnShop.bflyt", &sn);
        uint8_t *hub = member(&s, raw.p, "blyt/RdtBtnLR.bflyt", &hn);
        bool any = false;
        if (flags & HAS_SHOP) {
            Icon ic;
            read_shop(brand + SHOP_OFF, &ic);
            if (draw_shop(bntx, n, &ic)) {
                any = true;
                static const char *panes[] = {"P_Pict", "P_ShopFill1", "P_ShopFill2", "P_ShopFill3",
                                              "P_ShopFill4", "P_ShopFill5", "P_Effect"};
                for (int i = 0; shop && i < 7; i++) paint(shop, sn, panes[i], TEAL, WHITE, WHITE);
            }
        }
        if (flags & HAS_HUB) {
            uint32_t size;
            uint8_t *p = hub ? find_pic(hub, hn, "P_LR_00", &size) : NULL;
            float w = 0, h = 0;
            if (p) { memcpy(&w, p + 8 + 68, 4); memcpy(&h, p + 8 + 72, 4); }
            int drawn = draw_hub(bntx, n, brand + HUB_OFF, p && w <= 48 && h <= 48);
            if (drawn) {
                any = true;
                if (hub) {
                    if (drawn == HUB_COLOUR) paint(hub, hn, "P_LR_00", WHITE, BLACK, WHITE);   // texture colours
                    else paint(hub, hn, "P_LR_00", TEAL, WHITE, WHITE);
                    paint(hub, hn, "P_PictBase", WHITE, NAVY, NAVY);
                    paint(hub, hn, "P_Effect", TEAL, WHITE, WHITE);
                }
            }
        }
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
