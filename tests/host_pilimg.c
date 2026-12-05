// Runs pil_* on cases from a file written by tests/pilimg_check.py and writes the outputs.
// case: u32 kind (0 resize, 1 affine, 2 crop), i32 iw, ih, ow, oh, filter, wx0, wy0, wx1, wy1, u32 hasbox,
//       f64 box[4], f64 m[6], iw*ih bytes.  Output: per case (wx1-wx0)*(wy1-wy0) or ow*oh bytes.
#include <stdio.h>
#include <stdlib.h>
#include "../source/core/pilimg.h"
int main(int argc, char **argv) {
    if (argc != 3) return 2;
    FILE *f = fopen(argv[1], "rb"), *o = fopen(argv[2], "wb");
    if (!f || !o) return 1;
    for (;;) {
        int32_t h[11]; double box[4], m[6];
        if (fread(h, 4, 11, f) != 11) break;
        if (fread(box, 8, 4, f) != 4 || fread(m, 8, 6, f) != 6) return 1;
        int kind = h[0], iw = h[1], ih = h[2], ow = h[3], oh = h[4];
        uint8_t *in = malloc((size_t)iw * ih);
        if (fread(in, 1, (size_t)iw * ih, f) != (size_t)iw * ih) return 1;
        size_t on = kind == 0 ? (size_t)(h[8] - h[6]) * (h[9] - h[7]) : (size_t)ow * oh;
        uint8_t *out = malloc(on ? on : 1);
        if (kind == 0) { if (!pil_resize(in, iw, ih, ow, oh, h[5], h[10] ? box : NULL, h[6], h[7], h[8], h[9], out)) return 3; }
        else if (kind == 1) pil_affine_bicubic(in, iw, ih, ow, oh, m, out);
        else pil_crop(in, iw, ih, h[6], h[7], h[8], h[9], out);
        fwrite(out, 1, on, o);
        free(in); free(out);
    }
    fclose(o);
    return 0;
}
