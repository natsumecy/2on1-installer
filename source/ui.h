#pragma once
#include <switch.h>

#define UI_W 1280
#define UI_H 720

typedef u32 Color;                       // 0xAABBGGRR (RGBA8888 little-endian)
#define RGB(r, g, b) (0xFF000000u | (b) << 16 | (g) << 8 | (r))

bool ui_init(void);
void ui_exit(void);
u32 *ui_begin(void);                     // start a frame (cleared to the background)
void ui_end(void);

void ui_rect(int x, int y, int w, int h, int r, Color c);                  // rounded, anti-aliased
void ui_frame(int x, int y, int w, int h, int r, int t, Color c);          // rounded outline, width t
void ui_text(int x, int y, int size, Color c, const char *s);              // y = baseline
int ui_text_width(int size, const char *s);
void ui_text_center(int cx, int y, int size, Color c, const char *s);
