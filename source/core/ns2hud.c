// See ns2hud.h. Mirrors 2on1-ui patches/digits.py and what Pillow 13 does for
// ImageDraw.text((x, y), digit, font=ImageFont.truetype(ttf, 563), fill=255) on a black 'L' image
// (src/_imagingft.c font_render with anchor "la", FreeType 2.14.3 like Pillow's wheels): the glyph
// is loaded with FT_LOAD_DEFAULT (TrueType bytecode hinting) and rendered anti-aliased.
#include <stdlib.h>
#include <string.h>
#include <ft2build.h>
#include FT_FREETYPE_H
#include FT_GLYPH_H
#include "ns2hud.h"
#include "pilimg.h"
#include "tex.h"

#define FRAME_W 480
#define FRAME_H 720
#define FONT_PX 563
#define PIXEL(x) ((((x) + 32) & -64) >> 6)

struct Ns2Hud { FT_Library lib; FT_Face face; uint8_t *ttf; };

Ns2Hud *ns2hud_open(const uint8_t *ttf, size_t n) {
    Ns2Hud *h = calloc(1, sizeof *h);
    if (!h || !(h->ttf = malloc(n))) { free(h); return NULL; }
    memcpy(h->ttf, ttf, n);
    FT_Size_RequestRec req = {FT_SIZE_REQUEST_TYPE_NOMINAL, FONT_PX * 64, FONT_PX * 64, 0, 0};
    if (FT_Init_FreeType(&h->lib) || FT_New_Memory_Face(h->lib, h->ttf, (FT_Long)n, 0, &h->face)
        || FT_Request_Size(h->face, &req)) { ns2hud_close(h); return NULL; }
    return h;
}

void ns2hud_close(Ns2Hud *h) {
    if (!h) return;
    if (h->face) FT_Done_Face(h->face);
    if (h->lib) FT_Done_FreeType(h->lib);
    free(h->ttf);
    free(h);
}

// draw.text((x, y), str(d)): one glyph, horizontal, anchor "la", start (0, 0)
bool ns2hud_frame(Ns2Hud *h, int d, int x, int y, uint8_t frame[FRAME_W * FRAME_H]) {
    FT_Face face = h->face;
    memset(frame, 0, FRAME_W * FRAME_H);
    FT_UInt index = FT_Get_Char_Index(face, '0' + d);
    // bounding_box_and_anchors(): the pen line 0..advance plus the glyph's pixel cbox
    if (FT_Load_Glyph(face, index, FT_LOAD_DEFAULT)) return false;
    long advance = face->glyph->metrics.horiAdvance;
    FT_Glyph glyph;
    if (FT_Get_Glyph(face->glyph, &glyph)) return false;
    FT_BBox bb;
    FT_Glyph_Get_CBox(glyph, FT_GLYPH_BBOX_PIXELS, &bb);
    FT_Done_Glyph(glyph);
    int x_min = 0, x_max = 0, y_min = 0, y_max = 0;
    long adv = PIXEL(advance);
    if (adv > x_max) x_max = (int)adv;
    if (bb.xMax > x_max) x_max = (int)bb.xMax;
    if (bb.xMin < x_min) x_min = (int)bb.xMin;
    if (bb.yMax > y_max) y_max = (int)bb.yMax;
    if (bb.yMin < y_min) y_min = (int)bb.yMin;
    int y_anchor = (int)PIXEL(face->size->metrics.ascender);
    int width = x_max - x_min, height = y_max - y_min;
    int x_offset = x_min, y_offset = y_anchor - y_max;      // -x_anchor + x_min, y_anchor - y_max
    if (width <= 0 || height <= 0) return true;
    // font_render(): the glyph bitmap into a width x height mask
    if (FT_Load_Glyph(face, index, FT_LOAD_DEFAULT | FT_LOAD_RENDER)) return false;
    FT_GlyphSlot s = face->glyph;
    int mx_min = 0, my_max = 0;
    if (s->bitmap_top > my_max) my_max = s->bitmap_top;
    if (s->bitmap_left < mx_min) mx_min = s->bitmap_left;
    long pen_x = (long)(-mx_min) * 64, pen_y = (long)(-my_max) * 64;
    if (FT_Load_Glyph(face, index, FT_LOAD_DEFAULT | FT_LOAD_RENDER)) return false;
    s = face->glyph;
    FT_Bitmap *bm = &s->bitmap;
    if (bm->pixel_mode != FT_PIXEL_MODE_GRAY) return false;
    uint8_t *mask = calloc((size_t)width * height, 1);
    if (!mask) return false;
    int xx = (int)PIXEL(pen_x) + s->bitmap_left, yy = -((int)PIXEL(pen_y) + s->bitmap_top);
    int x0 = xx < 0 ? -xx : 0, x1 = (int)bm->width;
    if (xx + x1 > width) x1 = width - xx;
    for (unsigned r = 0; r < bm->rows; r++, yy++) {
        if (yy < 0 || yy >= height) continue;
        const uint8_t *src = bm->buffer + (long)r * bm->pitch;
        uint8_t *t = mask + (size_t)yy * width + xx;
        for (int k = x0; k < x1; k++)                          // blend: max of glyph coverages
            if (src[k] > t[k]) t[k] = src[k];
    }
    // draw_bitmap at (x + x_offset, y + y_offset): fill 255 through the mask onto black = the mask
    int ox = x + x_offset, oy = y + y_offset;
    for (int r = 0; r < height; r++) {
        int fy = oy + r;
        if (fy < 0 || fy >= FRAME_H) continue;
        for (int c = 0; c < width; c++) {
            int fx = ox + c;
            if (fx >= 0 && fx < FRAME_W) frame[fy * FRAME_W + fx] = mask[(size_t)r * width + c];
        }
    }
    free(mask);
    return true;
}

// digits.atlas() + correction (mod 256)
bool ns2hud_atlas(Ns2Hud *h, const int place[10][2], int w, int hh, const uint8_t *correction, uint8_t *out) {
    int g = hh / 10, tw = w * 6 / 7, th = g * 3 / 4, px = w / 14, py = g / 6;
    uint8_t *frame = malloc(FRAME_W * FRAME_H), *small = malloc((size_t)tw * th);
    bool ok = frame && small;
    memset(out, 0, (size_t)w * hh);
    for (int d = 0; ok && d < 10; d++) {
        ok = ns2hud_frame(h, d, place[d][0], place[d][1], frame)
             && pil_resize(frame, FRAME_W, FRAME_H, tw, th, PIL_LANCZOS, NULL, 0, 0, tw, th, small);
        for (int r = 0; ok && r < th; r++)
            for (int c = 0; c < tw; c++) {
                int ty = py + r, tx = px + c;
                if (ty < g && tx < w) out[(size_t)(d * g + ty) * w + tx] = small[(size_t)r * tw + c];
            }
    }
    for (size_t i = 0; ok && i < (size_t)w * hh; i++) out[i] = (uint8_t)(out[i] + correction[i]);
    free(frame); free(small);
    return ok;
}

// 2on1-ui assets/digits/place.txt: drawing origin of each digit in the 480 x 720 frame
static const int PLACE[10][2] = {{-22, 81}, {-3, 78}, {-18, 78}, {-27, 77}, {-10, 78},
                                 {-22, 70}, {-23, 70}, {-40, 70}, {-24, 82}, {-18, 85}};

bool ns2hud_texture(Ns2Hud *h, const char *name, uint8_t *out, size_t on, const char **why) {
    Tex t;
    if (strcmp(name, "OceanFontNumL^d") || !tex_find(out, on, name, &t) || t.fmt != 0x0201 || t.mips != 1
        || t.h % 10 || t.data + swizzled_size(t.w, t.h, 1, t.bh) > on) { if (why) *why = "HUD digit texture"; return false; }
    uint8_t *zero = calloc((size_t)t.w * t.h, 1), *a = malloc((size_t)t.w * t.h);
    bool ok = zero && a && ns2hud_atlas(h, PLACE, (int)t.w, (int)t.h, zero, a);
    if (ok) {                                    // the template holds the correction: add the rendering
        uint32_t gw = (t.w + 63) / 64;
        for (uint32_t y = 0; y < t.h; y++)
            for (uint32_t x = 0; x < t.w; x++) {
                uint8_t *p = out + t.data + gob_addr(x, y, gw, t.bh);
                *p = (uint8_t)(*p + a[(size_t)y * t.w + x]);
            }
    } else if (why) *why = "HUD digits";
    free(zero); free(a);
    return ok;
}
