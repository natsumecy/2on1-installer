// Software drawing on a 1280x720 RGBA8888 buffer. No libnx here, so the same code renders
// previews on a PC (tests/host_ui.c); ui_nx.c connects it to the console's framebuffer and font.
#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define UI_W 1280
#define UI_H 720

typedef uint32_t Color;                  // 0xAABBGGRR (RGBA8888 little-endian)
#define RGBA(r, g, b, a) ((uint32_t)(a) << 24 | (uint32_t)(b) << 16 | (uint32_t)(g) << 8 | (uint32_t)(r))
#define RGB(r, g, b) RGBA(r, g, b, 255)

// fonts: the main (standard) font and an optional fallback for code points it lacks
bool ui_font(const void *main, const void *fallback);
void ui_font_free(void);
// Simplified Chinese font: last fallback for everything, and first for CJK code points when on
// (Chinese UI; the main font's kanji are the Japanese forms).
bool ui_font_zh(const void *zh);
void ui_font_zh_first(bool on);

// drawing target (stride in pixels)
void ui_target(uint32_t *px, int stride);
void ui_clear(Color c);
void ui_dim(float a);                                                       // darken everything drawn so far

void ui_rect(int x, int y, int w, int h, int r, Color c);                  // rounded, anti-aliased
void ui_frame(int x, int y, int w, int h, int r, int t, Color c);          // rounded outline, width t
void ui_rainbow(int x, int y, int w, int h, int r, int t, float phase);    // successor cursor ring
void ui_hline(int x, int y, int w, int t, Color c, int fade);              // fade: px of soft ends
void ui_vline(int x, int y, int h, int t, Color c);
void ui_circle(float cx, float cy, float r, Color c);

void ui_text(int x, int y, int size, Color c, const char *s);              // y = baseline
int ui_text_width(int size, const char *s);
void ui_text_center(int cx, int y, int size, Color c, const char *s);
void ui_text_right(int rx, int y, int size, Color c, const char *s);
// Background the letters of inline button glyphs are cut out in (U+E0E0.. in text).
void ui_text_background(Color c);
// controller button glyph (white disc, letter cut out): 'A', 'B', 'X', 'Y', '+', '-'; returns width
int ui_button_glyph(int x, int y, int size, char b, Color disc, Color letter);
