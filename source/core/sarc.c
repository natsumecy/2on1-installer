// SARC, ported from twoonone/formats/sarc.py.
#include <stdlib.h>
#include <string.h>
#include "sarc.h"

bool sarc_open(Sarc *s, const uint8_t *d, size_t n) {
    memset(s, 0, sizeof *s);
    if (n < 0x14 || memcmp(d, "SARC", 4) || d[6] != 0xff || d[7] != 0xfe) return false;
    uint16_t sfat = rd16le(d + 4);
    uint16_t fat_len = rd16le(d + sfat + 4), count = rd16le(d + sfat + 6);
    uint32_t table = sfat + fat_len, sfnt = table + count * 16;
    if (sfnt + 8 > n || memcmp(d + sfnt, "SFNT", 4)) return false;
    uint32_t names = sfnt + rd16le(d + sfnt + 4);
    s->d = d; s->n = n; s->data = rd32le(d + 12); s->count = count;
    s->e = calloc(count, sizeof(SarcEntry));
    if (!s->e) return false;
    for (int i = 0; i < count; i++) {
        const uint8_t *f = d + table + i * 16;
        uint32_t flags = rd32le(f + 4);
        if (!(flags >> 24)) { sarc_close(s); return false; }
        s->e[i].name = (const char *)d + names + (flags & 0xffffff) * 4;
        s->e[i].start = s->data + rd32le(f + 8);
        s->e[i].end = s->data + rd32le(f + 12);
        if (s->e[i].end > n || s->e[i].start > s->e[i].end) { sarc_close(s); return false; }
    }
    return true;
}

void sarc_close(Sarc *s) { free(s->e); s->e = NULL; }

int sarc_find(const Sarc *s, const char *name) {
    for (int i = 0; i < s->count; i++) if (!strcmp(s->e[i].name, name)) return i;
    return -1;
}


bool sarc_repack(const Sarc *s, const uint8_t *const *files, const size_t *sizes, Buf *out) {
    out->n = 0;
    if (!buf_put(out, s->d, s->data)) return false;
    uint16_t sfat = rd16le(s->d + 4);
    uint32_t table = sfat + rd16le(s->d + sfat + 4);
    int *order = malloc(s->count * sizeof(int));
    if (!order) return false;
    for (int i = 0; i < s->count; i++) order[i] = i;
    // insertion sort by original start (stable; Python sorts (start, fat entry, name) tuples, and
    // starts are distinct for distinct files)
    for (int i = 1; i < s->count; i++) {
        int v = order[i], j = i - 1;
        while (j >= 0 && (s->e[order[j]].start > s->e[v].start ||
                          (s->e[order[j]].start == s->e[v].start && order[j] > v))) { order[j + 1] = order[j]; j--; }
        order[j + 1] = v;
    }
    bool ok = true;
    for (int k = 0; k < s->count && ok; k++) {
        int i = order[k];
        uint32_t abs = s->e[i].start;
        uint32_t align = abs ? (abs & -abs) : 0x1000;
        if (align > 0x1000) align = 0x1000;
        ok = buf_zero(out, (align - out->n % align) % align);
        uint32_t new_start = out->n - s->data;
        const uint8_t *src = files && files[i] ? files[i] : s->d + s->e[i].start;
        size_t len = files && files[i] ? sizes[i] : s->e[i].end - s->e[i].start;
        ok = ok && buf_put(out, src, len);
        if (ok) {
            wr32le(out->p + table + 16 * i + 8, new_start);
            wr32le(out->p + table + 16 * i + 12, out->n - s->data);
        }
    }
    free(order);
    if (ok) wr32le(out->p + 8, out->n);
    return ok;
}
