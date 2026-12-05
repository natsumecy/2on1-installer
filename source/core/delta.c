#include <string.h>
#include "delta.h"

bool delta_apply(const uint8_t *src, size_t src_n, const uint8_t *d, size_t n, Buf *out) {
    out->n = 0;
    if (n < 12 || memcmp(d, "2D01", 4)) return false;
    uint32_t size = rd32le(d + 4), count = rd32le(d + 8);
    if (!buf_reserve(out, size)) return false;
    size_t p = 12;
    for (uint32_t i = 0; i < count; i++) {
        if (p >= n) return false;
        uint8_t t = d[p];
        if (t == 0) {
            if (p + 9 > n) return false;
            uint32_t o = rd32le(d + p + 1), l = rd32le(d + p + 5);
            if ((size_t)o + l > src_n || !buf_put(out, src + o, l)) return false;
            p += 9;
        } else if (t == 1) {
            if (p + 5 > n) return false;
            uint32_t l = rd32le(d + p + 1);
            if (p + 5 + l > n || !buf_put(out, d + p + 5, l)) return false;
            p += 5 + l;
        } else if (t == 2) {
            if (p + 6 > n) return false;
            uint32_t l = rd32le(d + p + 2);
            if (!buf_reserve(out, out->n + l)) return false;
            memset(out->p + out->n, d[p + 1], l); out->n += l;
            p += 6;
        } else return false;
    }
    return out->n == size && p == n;
}
