// The few Pillow operations 2on1's icon code uses, on 8-bit single-channel ('L') images, with the
// same arithmetic as Pillow 13 (libImaging Resample.c / Geometry.c) so results are identical.
#pragma once
#include <stdbool.h>
#include <stdint.h>

enum { PIL_BOX, PIL_BICUBIC, PIL_LANCZOS };

// Image.resize((ow, oh), filter, box) (box NULL = the whole image). Only the output window
// [wx0, wx1) x [wy0, wy1) is computed (what a following crop() keeps; same pixel values): out is
// (wx1 - wx0) x (wy1 - wy0). Pass 0, 0, ow, oh for all of it.
bool pil_resize(const uint8_t *in, int iw, int ih, int ow, int oh, int filter, const double *box,
                int wx0, int wy0, int wx1, int wy1, uint8_t *out);
// Image.transform((ow, oh), AFFINE, m, BICUBIC): output pixel (x, y) samples the input at
// (m0 (x + .5) + m1 (y + .5) + m2, m3 (x + .5) + m4 (y + .5) + m5); outside -> 0.
void pil_affine_bicubic(const uint8_t *in, int iw, int ih, int ow, int oh, const double m[6], uint8_t *out);
// Image.crop((x0, y0, x1, y1)): parts outside the image are 0.
void pil_crop(const uint8_t *in, int iw, int ih, int x0, int y0, int x1, int y1, uint8_t *out);
