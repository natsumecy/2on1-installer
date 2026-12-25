// Software drawing (see ui.h). Text: stb_truetype (public domain) with a glyph cache.
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include "ui.h"
#define STB_TRUETYPE_IMPLEMENTATION
#define STBTT_STATIC
#include "third_party/stb_truetype.h"

static uint32_t *g_px;
static int g_stride;
static stbtt_fontinfo g_font, g_fallback, g_zh;
static bool g_have_fallback, g_have_zh, g_zh_first;

// ---- fonts ----
typedef struct { uint32_t cp; int size, w, h, xoff, yoff, adv; unsigned char *bmp; } Glyph;
#define NCACHE 1024
static Glyph g_cache[NCACHE];

bool ui_font(const void *main, const void *fallback) {
    const unsigned char *m = main, *f = fallback;
    if (!stbtt_InitFont(&g_font, m, stbtt_GetFontOffsetForIndex(m, 0))) return false;
    g_have_fallback = f && stbtt_InitFont(&g_fallback, f, stbtt_GetFontOffsetForIndex(f, 0));
    return true;
}

bool ui_font_zh(const void *zh) {
    const unsigned char *z = zh;
    g_have_zh = z && stbtt_InitFont(&g_zh, z, stbtt_GetFontOffsetForIndex(z, 0));
    return g_have_zh;
}

void ui_font_zh_first(bool on) {
    if (on == g_zh_first) return;
    g_zh_first = on;
    ui_font_free();                                        // cached glyphs may come from the other font
}

void ui_font_free(void) {
    for (int i = 0; i < NCACHE; i++) { free(g_cache[i].bmp); g_cache[i].bmp = NULL; g_cache[i].cp = 0; }
}

static Glyph *glyph(uint32_t cp, int size) {
    Glyph *g = &g_cache[(cp * 31 + size) % NCACHE];
    if (g->bmp && g->cp == cp && g->size == size) return g;
    free(g->bmp);
    stbtt_fontinfo *f = &g_font;
    int idx = 0, adv, lsb;
    bool cjk = cp >= 0x2E80;                               // CJK, kana, fullwidth forms
    uint32_t look = cp == 0xA0 ? ' ' : cp;                 // no-break space (French): drawn as a space
    if (cjk && g_zh_first && g_have_zh && (idx = stbtt_FindGlyphIndex(&g_zh, look))) f = &g_zh;
    else if ((idx = stbtt_FindGlyphIndex(&g_font, look))) f = &g_font;
    else if (g_have_fallback && (idx = stbtt_FindGlyphIndex(&g_fallback, look))) f = &g_fallback;
    else if (g_have_zh && (idx = stbtt_FindGlyphIndex(&g_zh, look))) f = &g_zh;
    else f = &g_font;
    float sc = stbtt_ScaleForMappingEmToPixels(f, size);
    stbtt_GetGlyphHMetrics(f, idx, &adv, &lsb);
    g->cp = cp; g->size = size; g->adv = (int)lroundf(adv * sc);
    g->bmp = stbtt_GetGlyphBitmap(f, sc, sc, idx, &g->w, &g->h, &g->xoff, &g->yoff);
    if (!g->bmp) g->bmp = calloc(1, 1), g->w = g->h = 0;
    return g;
}

static uint32_t next_cp(const unsigned char **pp) {
    const unsigned char *p = *pp;
    uint32_t cp = *p;
    if (cp >= 0x80) {                                      // UTF-8
        int n = cp >= 0xF0 ? 3 : cp >= 0xE0 ? 2 : 1;
        cp &= 0x3F >> n;
        while (n-- && p[1]) cp = cp << 6 | (*++p & 0x3F);
    }
    *pp = p + 1;
    return cp;
}

// ---- pixels ----
void ui_target(uint32_t *px, int stride) { g_px = px; g_stride = stride; }

void ui_clear(Color c) {
    for (int y = 0; y < UI_H; y++) for (int x = 0; x < UI_W; x++) g_px[y * g_stride + x] = c;
}

void ui_dim(float a) {
    uint32_t k = (uint32_t)((1 - a) * 256);
    for (int y = 0; y < UI_H; y++) for (int x = 0; x < UI_W; x++) {
        uint32_t *p = &g_px[y * g_stride + x], d = *p;
        *p = 0xFF000000u | (((d >> 16 & 255) * k >> 8) << 16) | (((d >> 8 & 255) * k >> 8) << 8) | ((d & 255) * k >> 8);
    }
}

static inline void blend_rgb(int x, int y, int r, int g, int b, float a) {
    if (x < 0 || y < 0 || x >= UI_W || y >= UI_H || a <= 0) return;
    if (a > 1) a = 1;
    uint32_t *p = &g_px[y * g_stride + x], d = *p;
    int dr = d & 255, dg = d >> 8 & 255, db = d >> 16 & 255;
    *p = 0xFF000000u | (uint32_t)(db + (b - db) * a) << 16 | (uint32_t)(dg + (g - dg) * a) << 8 | (uint32_t)(dr + (r - dr) * a);
}

static inline void blend(int x, int y, Color c, float a) {
    blend_rgb(x, y, c & 255, c >> 8 & 255, c >> 16 & 255, a * ((c >> 24) & 255) / 255.0f);
}

// Coverage of a pixel centre by a rounded rectangle (signed distance, 1 px anti-aliasing).
static float cover(float px, float py, float x, float y, float w, float h, float r) {
    if (w <= 0 || h <= 0) return 0;
    if (r > w / 2) r = w / 2;
    if (r > h / 2) r = h / 2;
    float cx = px < x + r ? x + r : px > x + w - r ? x + w - r : px;
    float cy = py < y + r ? y + r : py > y + h - r ? y + h - r : py;
    float d;
    if (cx != px && cy != py) { float dx = px - cx, dy = py - cy; d = sqrtf(dx * dx + dy * dy) - r; }
    else if (cx != px) d = fabsf(px - cx) - r;
    else if (cy != py) d = fabsf(py - cy) - r;
    else d = -fminf(fminf(px - x, x + w - px), fminf(py - y, y + h - py));
    float a = 0.5f - d;
    return a < 0 ? 0 : a > 1 ? 1 : a;
}

void ui_rect(int x, int y, int w, int h, int r, Color c) {
    int rr = r + 1;
    for (int py = y; py < y + h; py++) for (int px = x; px < x + w; px++) {
        bool edge = px < x + rr || px >= x + w - rr || py < y + rr || py >= y + h - rr;
        blend(px, py, c, edge ? cover(px + 0.5f, py + 0.5f, x, y, w, h, r) : 1);
    }
}

void ui_frame(int x, int y, int w, int h, int r, int t, Color c) {
    for (int py = y; py < y + h; py++) for (int px = x; px < x + w; px++) {
        if (px > x + t + r + 1 && px < x + w - t - r - 2 && py > y + t + 1 && py < y + h - t - 2) continue;
        if (py > y + t + r + 1 && py < y + h - t - r - 2 && px > x + t + 1 && px < x + w - t - 2) continue;
        float o = cover(px + 0.5f, py + 0.5f, x, y, w, h, r);
        float i = cover(px + 0.5f, py + 0.5f, x + t, y + t, w - 2 * t, h - 2 * t, r > t ? r - t : 0);
        blend(px, py, c, o - i);
    }
}

// The successor's cursor colours (2on1-ui twoonone/patches/cursor.py ANCHORS): 90 degrees apart,
// clockwise from +x (y down), linear in between; the angle is taken in the square-normalised
// rect and the gradient turns once per 400 frames.
static const float ANCH[5][3] = {{0xCC, 0xF7, 0xFF}, {0x88, 0x77, 0xFF}, {0xFF, 0xCC, 0xCC}, {0x00, 0x66, 0xFF}, {0xCC, 0xF7, 0xFF}};

void ui_rainbow(int x, int y, int w, int h, int r, int t, float phase) {
    float cx = x + w / 2.0f, cy = y + h / 2.0f;
    for (int py = y; py < y + h; py++) for (int px = x; px < x + w; px++) {
        if (px > x + t + r + 1 && px < x + w - t - r - 2 && py > y + t + 1 && py < y + h - t - 2) continue;
        if (py > y + t + r + 1 && py < y + h - t - r - 2 && px > x + t + 1 && px < x + w - t - 2) continue;
        float o = cover(px + 0.5f, py + 0.5f, x, y, w, h, r);
        float i = cover(px + 0.5f, py + 0.5f, x + t, y + t, w - 2 * t, h - 2 * t, r > t ? r - t : 0);
        float a = o - i;
        if (a <= 0) continue;
        float deg = atan2f((py + 0.5f - cy) / (h / 2.0f), (px + 0.5f - cx) / (w / 2.0f)) * 57.29578f - phase;
        deg = fmodf(deg, 360); if (deg < 0) deg += 360;
        int k = (int)(deg / 90); float f = deg / 90 - k;
        blend_rgb(px, py, ANCH[k][0] + (ANCH[k + 1][0] - ANCH[k][0]) * f, ANCH[k][1] + (ANCH[k + 1][1] - ANCH[k][1]) * f,
                  ANCH[k][2] + (ANCH[k + 1][2] - ANCH[k][2]) * f, a);
    }
}

void ui_hline(int x, int y, int w, int t, Color c, int fade) {
    for (int px = x; px < x + w; px++) {
        float a = 1;
        if (fade) { float e = fminf(px - x + 0.5f, x + w - px - 0.5f) / fade; if (e < 1) a = e; }
        for (int k = 0; k < t; k++) blend(px, y + k, c, a);
    }
}

void ui_vline(int x, int y, int h, int t, Color c) {
    for (int py = y; py < y + h; py++) for (int k = 0; k < t; k++) blend(x + k, py, c, 1);
}

void ui_circle(float cx, float cy, float r, Color c) {
    for (int py = (int)(cy - r - 1); py <= (int)(cy + r + 1); py++)
        for (int px = (int)(cx - r - 1); px <= (int)(cx + r + 1); px++) {
            float dx = px + 0.5f - cx, dy = py + 0.5f - cy;
            float a = r + 0.5f - sqrtf(dx * dx + dy * dy);
            if (a > 0) blend(px, py, c, a > 1 ? 1 : a);
        }
}

// ---- text ----
// Nintendo extension-font code points for controller buttons, drawn as our own glyphs.
static char button_of(uint32_t cp) {
    switch (cp) {
    case 0xE0E0: return 'A'; case 0xE0E1: return 'B'; case 0xE0E2: return 'X'; case 0xE0E3: return 'Y';
    case 0xE0EF: return '+'; case 0xE0F0: return '-';
    }
    return 0;
}

static uint32_t g_text_bg = 0xFF1C1C1Cu;
void ui_text_background(Color c) { g_text_bg = c; }

void ui_text(int x, int y, int size, Color c, const char *s) {
    int pen = x;
    for (const unsigned char *p = (const unsigned char *)s; *p;) {
        uint32_t cp = next_cp(&p);
        char b = button_of(cp);
        if (b) { pen += ui_button_glyph(pen, y, size + 2, b, c, g_text_bg) + size / 6; continue; }
        Glyph *g = glyph(cp, size);
        for (int row = 0; row < g->h; row++)
            for (int col = 0; col < g->w; col++)
                blend(pen + g->xoff + col, y + g->yoff + row, c, g->bmp[row * g->w + col] / 255.0f);
        pen += g->adv;
    }
}

int ui_text_width(int size, const char *s) {
    int w = 0;
    for (const unsigned char *p = (const unsigned char *)s; *p;) {
        uint32_t cp = next_cp(&p);
        w += button_of(cp) ? size + 2 + size / 6 : glyph(cp, size)->adv;
    }
    return w;
}

void ui_text_center(int cx, int y, int size, Color c, const char *s) { ui_text(cx - ui_text_width(size, s) / 2, y, size, c, s); }
void ui_text_right(int rx, int y, int size, Color c, const char *s) { ui_text(rx - ui_text_width(size, s), y, size, c, s); }

int ui_button_glyph(int x, int y, int size, char b, Color disc, Color letter) {
    float r = size / 2.0f, cx = x + r, cy = y - r * 0.72f;          // y = text baseline
    ui_circle(cx, cy, r, disc);
    if (b == '+' || b == '-') {
        float l = r * 0.95f, th = r * 0.24f;
        ui_rect((int)lroundf(cx - l / 2), (int)lroundf(cy - th / 2), (int)lroundf(l), (int)lroundf(th), 0, letter);
        if (b == '+') ui_rect((int)lroundf(cx - th / 2), (int)lroundf(cy - l / 2), (int)lroundf(th), (int)lroundf(l), 0, letter);
    } else {
        char s[2] = {b, 0};
        int fs = (int)(size * 0.66f);
        Glyph *g = glyph((unsigned char)b, fs);
        int gx = (int)lroundf(cx - g->w / 2.0f), gy = (int)lroundf(cy - g->h / 2.0f);
        (void)s;
        for (int row = 0; row < g->h; row++)
            for (int col = 0; col < g->w; col++)
                blend(gx + col, gy + row, letter, g->bmp[row * g->w + col] / 255.0f);
    }
    return size;
}
