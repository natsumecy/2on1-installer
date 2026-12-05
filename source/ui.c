// Software UI: libnx framebuffer + stb_truetype with the console's shared system font.
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include "ui.h"
#define STB_TRUETYPE_IMPLEMENTATION
#define STBTT_STATIC
#include "third_party/stb_truetype.h"

static Framebuffer g_fb;
static u32 *g_px;
static u32 g_stride;
static stbtt_fontinfo g_font, g_ext;   // standard + Nintendo extension (button icons)
static bool g_have_ext;

// Glyph cache: rendered coverage bitmaps keyed by (code point, pixel size).
typedef struct { u32 cp; int size, w, h, xoff, yoff, adv; unsigned char *bmp; } Glyph;
#define NCACHE 1024
static Glyph g_cache[NCACHE];

static Glyph *glyph(u32 cp, int size) {
    Glyph *g = &g_cache[(cp * 31 + size) % NCACHE];
    if (g->bmp && g->cp == cp && g->size == size) return g;
    free(g->bmp);
    stbtt_fontinfo *f = &g_font;
    int idx = stbtt_FindGlyphIndex(f, cp), adv, lsb;
    if (!idx && g_have_ext && (idx = stbtt_FindGlyphIndex(&g_ext, cp))) f = &g_ext;
    float sc = stbtt_ScaleForMappingEmToPixels(f, size);
    stbtt_GetGlyphHMetrics(f, idx, &adv, &lsb);
    g->cp = cp; g->size = size; g->adv = (int)lroundf(adv * sc);
    g->bmp = stbtt_GetGlyphBitmap(f, sc, sc, idx, &g->w, &g->h, &g->xoff, &g->yoff);
    if (!g->bmp) g->bmp = calloc(1, 1), g->w = g->h = 0;
    return g;
}

static u32 next_cp(const unsigned char **pp) {
    const unsigned char *p = *pp;
    u32 cp = *p;
    if (cp >= 0x80) {                                      // UTF-8
        int n = cp >= 0xF0 ? 3 : cp >= 0xE0 ? 2 : 1;
        cp &= 0x3F >> n;
        while (n-- && p[1]) cp = cp << 6 | (*++p & 0x3F);
    }
    *pp = p + 1;
    return cp;
}

#define BG RGB(0x1c, 0x1c, 0x1e)

bool ui_init(void) {
    if (R_FAILED(framebufferCreate(&g_fb, nwindowGetDefault(), UI_W, UI_H, PIXEL_FORMAT_RGBA_8888, 2))) return false;
    framebufferMakeLinear(&g_fb);
    PlFontData font;
    if (R_FAILED(plInitialize(PlServiceType_User)) || R_FAILED(plGetSharedFontByType(&font, PlSharedFontType_Standard))) return false;
    if (!stbtt_InitFont(&g_font, font.address, stbtt_GetFontOffsetForIndex(font.address, 0))) return false;
    PlFontData ext;
    g_have_ext = R_SUCCEEDED(plGetSharedFontByType(&ext, PlSharedFontType_NintendoExt)) &&
                 stbtt_InitFont(&g_ext, ext.address, stbtt_GetFontOffsetForIndex(ext.address, 0));
    return true;
}

void ui_exit(void) {
    for (int i = 0; i < NCACHE; i++) free(g_cache[i].bmp);
    plExit();
    framebufferClose(&g_fb);
}

u32 *ui_begin(void) {
    g_px = framebufferBegin(&g_fb, &g_stride);
    g_stride /= 4;
    for (int y = 0; y < UI_H; y++) for (int x = 0; x < UI_W; x++) g_px[y * g_stride + x] = BG;
    return g_px;
}

void ui_end(void) { framebufferEnd(&g_fb); }

static inline void blend(int x, int y, Color c, float a) {
    if (x < 0 || y < 0 || x >= UI_W || y >= UI_H || a <= 0) return;
    a *= ((c >> 24) & 255) / 255.0f;
    if (a > 1) a = 1;
    u32 *p = &g_px[y * g_stride + x], d = *p;
    u32 r = (c & 255) * a + (d & 255) * (1 - a);
    u32 g = ((c >> 8) & 255) * a + ((d >> 8) & 255) * (1 - a);
    u32 b = ((c >> 16) & 255) * a + ((d >> 16) & 255) * (1 - a);
    *p = 0xFF000000u | b << 16 | g << 8 | r;
}

// Coverage of a pixel by a rounded rectangle (signed distance, 1 px anti-aliasing).
static float cover(float px, float py, float x, float y, float w, float h, float r) {
    float cx = px < x + r ? x + r : px > x + w - r ? x + w - r : px;
    float cy = py < y + r ? y + r : py > y + h - r ? y + h - r : py;
    float dx = px - cx, dy = py - cy;
    float d;
    if ((px < x + r || px > x + w - r) && (py < y + r || py > y + h - r)) d = sqrtf(dx * dx + dy * dy) - r;
    else {
        float ex = fminf(px - x, x + w - px), ey = fminf(py - y, y + h - py);
        d = -fminf(ex, ey);
    }
    float a = 0.5f - d;
    return a < 0 ? 0 : a > 1 ? 1 : a;
}

void ui_rect(int x, int y, int w, int h, int r, Color c) {
    for (int py = y; py < y + h; py++) for (int px = x; px < x + w; px++) {
        bool edge = (px < x + r + 1 || px >= x + w - r - 1) && (py < y + r + 1 || py >= y + h - r - 1);
        float a = edge || px == x || py == y || px == x + w - 1 || py == y + h - 1 ? cover(px + 0.5f, py + 0.5f, x, y, w, h, r) : 1;
        blend(px, py, c, a);
    }
}

void ui_frame(int x, int y, int w, int h, int r, int t, Color c) {
    for (int py = y; py < y + h; py++) for (int px = x; px < x + w; px++) {
        float o = cover(px + 0.5f, py + 0.5f, x, y, w, h, r);
        float i = cover(px + 0.5f, py + 0.5f, x + t, y + t, w - 2 * t, h - 2 * t, r > t ? r - t : 0);
        blend(px, py, c, o - i);
    }
}

void ui_text(int x, int y, int size, Color c, const char *s) {
    int pen = x;
    for (const unsigned char *p = (const unsigned char *)s; *p;) {
        Glyph *g = glyph(next_cp(&p), size);
        for (int row = 0; row < g->h; row++)
            for (int col = 0; col < g->w; col++)
                blend(pen + g->xoff + col, y + g->yoff + row, c, g->bmp[row * g->w + col] / 255.0f);
        pen += g->adv;
    }
}

int ui_text_width(int size, const char *s) {
    int w = 0;
    for (const unsigned char *p = (const unsigned char *)s; *p;) w += glyph(next_cp(&p), size)->adv;
    return w;
}

void ui_text_center(int cx, int y, int size, Color c, const char *s) { ui_text(cx - ui_text_width(size, s) / 2, y, size, c, s); }
