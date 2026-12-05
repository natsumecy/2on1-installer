#include <stdlib.h>
#include <string.h>
#include "buf.h"

bool buf_reserve(Buf *b, size_t cap) {
    if (cap <= b->cap) return true;
    size_t c = b->cap ? b->cap : 4096;
    while (c < cap) c *= 2;
    uint8_t *p = realloc(b->p, c);
    if (!p) return false;
    b->p = p; b->cap = c;
    return true;
}
bool buf_put(Buf *b, const void *src, size_t n) {
    if (!buf_reserve(b, b->n + n)) return false;
    memcpy(b->p + b->n, src, n); b->n += n;
    return true;
}
bool buf_byte(Buf *b, uint8_t v) { return buf_put(b, &v, 1); }
bool buf_zero(Buf *b, size_t n) {
    if (!buf_reserve(b, b->n + n)) return false;
    memset(b->p + b->n, 0, n); b->n += n;
    return true;
}
void buf_free(Buf *b) { free(b->p); b->p = NULL; b->n = b->cap = 0; }
