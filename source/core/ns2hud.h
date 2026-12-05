// 2on1 UI Pro HUD digits: the successor's HUD font (the user's own font archive) rendered like
// 2on1-ui patches/digits.py (Pillow + FreeType 2.14.3), then 2on1-ui's per-pixel correction added.
#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

typedef struct Ns2Hud Ns2Hud;
Ns2Hud *ns2hud_open(const uint8_t *ttf, size_t n);        // ttf: ns2_font_ttf()
void ns2hud_close(Ns2Hud *h);
// digit d drawn at (x, y) in a black 480 x 720 frame
bool ns2hud_frame(Ns2Hud *h, int d, int x, int y, uint8_t *frame);
// the w x h atlas (ten cells stacked), correction added modulo 256
bool ns2hud_atlas(Ns2Hud *h, const int place[10][2], int w, int hh, const uint8_t *correction, uint8_t *out);
// TEXOP_HUD: adds the digit rendering to texture `name` of the template BNTX (which holds the correction).
bool ns2hud_texture(Ns2Hud *h, const char *name, uint8_t *out, size_t out_n, const char **why);
