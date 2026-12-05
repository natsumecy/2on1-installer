// See ns2.h. Parsing follows 2on1-ui: digits.font_from_archive, ns2inputs._textures, bars.parse /
// amta_name (including its exact name rule, which the tables rely on).
#include <dirent.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include "zstd.h"
#include "ns2.h"
#include "ns2_need.h"
#include "sarc.h"

const char *const NS2_FILE_NAMES[NS2_NFILES] = {
    "Font.Nin_Ounce_NVN2.bfarc.zs",
    "Boot.SystemApplet.500.Nin_Ounce_NVN2.blarc.zs",
    "Static.SystemApplet.500.bars.zs",
    "Static.OverlayApplet.500.bars.zs",
};

bool ns2_folder_exists(const char *dir) {
    struct stat st;
    return stat(dir, &st) == 0 && S_ISDIR(st.st_mode);
}

static bool slurp(const char *path, uint8_t **d, size_t *n) {
    FILE *f = fopen(path, "rb");
    if (!f) return false;
    fseek(f, 0, SEEK_END); long len = ftell(f); fseek(f, 0, SEEK_SET);
    if (len <= 0 || len > 64 << 20) { fclose(f); return false; }
    *d = malloc(len);
    bool ok = *d && fread(*d, 1, len, f) == (size_t)len;
    fclose(f);
    if (!ok) { free(*d); return false; }
    *n = len;
    return true;
}

bool ns2_unzstd(const uint8_t *in, size_t n, uint8_t **out, size_t *on) {
    ZSTD_DStream *z = ZSTD_createDStream();
    if (!z) return false;
    size_t cap = n * 4 + (1 << 16), len = 0;
    uint8_t *b = malloc(cap);
    ZSTD_inBuffer ib = {in, n, 0};
    bool ok = b != NULL;
    while (ok) {
        if (len == cap) { uint8_t *nb = realloc(b, cap * 2); if (!nb) { ok = false; break; } b = nb; cap *= 2; }
        ZSTD_outBuffer ob = {b + len, cap - len, 0};
        size_t r = ZSTD_decompressStream(z, &ob, &ib);
        if (ZSTD_isError(r)) { ok = false; break; }
        len += ob.pos;
        if (r == 0 && ib.pos == ib.size) break;              // frame done, input used up
        if (ob.pos == 0 && ib.pos == ib.size && r != 0) { ok = false; break; }   // truncated
        if (cap > (256u << 20)) { ok = false; break; }
    }
    ZSTD_freeDStream(z);
    if (!ok) { free(b); return false; }
    *out = b; *on = len;
    return true;
}

const uint8_t *ns2_member(const uint8_t *d, size_t n, const char *name, size_t *mn) {
    Sarc s;
    if (n < 4 || memcmp(d, "SARC", 4) || !sarc_open(&s, d, n)) return NULL;
    int i = sarc_find(&s, name);
    const uint8_t *p = NULL;
    if (i >= 0) {                                        // entry offsets are absolute (sarc_open checked them)
        p = d + s.e[i].start;
        *mn = s.e[i].end - s.e[i].start;
    }
    sarc_close(&s);
    return p;
}

bool ns2_font_ttf(const uint8_t *sarc, size_t n, uint8_t **ttf, size_t *tn) {
    size_t bn;
    const uint8_t *b = ns2_member(sarc, n, NS2_FONT_MEMBER, &bn);
    if (!b || bn < 12) return false;
    static const uint8_t magic[4] = {0x7f, 0x9a, 0x02, 0x18};
    // Key as one 32-bit word, bytes taken by shifting. (Apple clang 21 -O2 miscompiled the
    // table form t[i] = b[8 + i] ^ key[i % 4]: its vector loop read 64 bytes of stack as the key.)
    uint32_t kw = 0;
    for (int i = 0; i < 4; i++) kw |= (uint32_t)(uint8_t)(b[i] ^ magic[i]) << (8 * i);
    uint32_t len = 0;
    for (int i = 0; i < 4; i++) len = len << 8 | (uint8_t)(b[4 + i] ^ (uint8_t)(kw >> (8 * i)));
    if (len == 0 || len > bn - 8) return false;
    uint8_t *t = malloc(len);
    if (!t) return false;
    for (uint32_t i = 0; i < len; i++) t[i] = b[8 + i] ^ (uint8_t)(kw >> (8 * (i & 3)));
    *ttf = t; *tn = len;
    return true;
}

static uint64_t rd64(const uint8_t *p) { return rd32le(p) | (uint64_t)rd32le(p + 4) << 32; }

// Does the successor BNTX hold a texture called name? (BRTI scan, as ns2inputs._textures)
static bool has_texture(const uint8_t *b, size_t n, const char *name) {
    size_t len = strlen(name);
    for (size_t o = 0; o + 0x78 <= n; o++) {
        if (memcmp(b + o, "BRTI", 4)) continue;
        uint64_t at = rd64(b + o + 0x60);
        if (at + 2 > n) continue;
        uint16_t nl = rd16le(b + at);
        if (nl == len && at + 2 + nl <= n && !memcmp(b + at + 2, name, len)) return true;
    }
    return false;
}

// AMTA name exactly as bars.amta_name: the block without trailing NULs, after its last NUL.
static bool amta_is(const uint8_t *d, size_t n, uint32_t o, const char *name) {
    if ((size_t)o + 12 > n || memcmp(d + o, "AMTA", 4)) return false;
    uint32_t size = rd32le(d + o + 8);
    if (size > n - o) size = n - o;
    size_t end = size;
    while (end && d[o + end - 1] == 0) end--;
    size_t start = end;
    while (start && d[o + start - 1] != 0) start--;
    size_t len = strlen(name);
    return end - start == len && !memcmp(d + o + start, name, len);
}

static bool bars_has(const uint8_t *d, size_t n, const char *name) {
    if (n < 0x10 || memcmp(d, "BARS", 4)) return false;
    uint32_t cnt = rd32le(d + 0x0c);
    size_t p = 0x10 + 4 * (size_t)cnt;
    if (p + 8 * (size_t)cnt > n) return false;
    for (uint32_t i = 0; i < cnt; i++)
        if (amta_is(d, n, rd32le(d + p + 8 * i), name)) return true;
    return false;
}

static void note(Ns2Report *r, int f, const char *what) {
    if (!r->detail[f][0]) snprintf(r->detail[f], sizeof r->detail[f], "%s", what);
}

static void check_items(Ns2Report *r, int f, const uint8_t *d, size_t n, const char *const *names, int count,
                        bool (*has)(const uint8_t *, size_t, const char *)) {
    for (int i = 0; i < count; i++)
        if (!has(d, n, names[i])) {
            if (!r->missing[f]) snprintf(r->detail[f], sizeof r->detail[f], "missing %s", names[i]);
            r->missing[f]++;
        }
    r->state[f] = r->missing[f] ? NS2_INCOMPLETE : NS2_OK;
}

bool ns2_check(const char *dir, Ns2Report *r) {
    memset(r, 0, sizeof *r);
    char path[512];
    for (int f = 0; f < NS2_NFILES; f++) {
        snprintf(path, sizeof path, "%s/%s", dir, NS2_FILE_NAMES[f]);
        uint8_t *raw, *d;
        size_t rn, n;
        if (!slurp(path, &raw, &rn)) { r->state[f] = NS2_ABSENT; note(r, f, "Not found"); continue; }
        bool z = ns2_unzstd(raw, rn, &d, &n);
        free(raw);
        if (!z) { r->state[f] = NS2_BAD; note(r, f, "Not a .zs file"); continue; }
        if (f == NS2_FONT) {
            uint8_t *ttf; size_t tn;
            if (!ns2_font_ttf(d, n, &ttf, &tn)) { r->state[f] = NS2_BAD; note(r, f, "No HUD font inside"); }
            else {
                uint32_t m = rd32be(ttf);
                r->state[f] = m == 0x00010000 || m == 0x74727565 || m == 0x4f54544f ? NS2_OK : NS2_BAD;
                if (r->state[f] == NS2_BAD) note(r, f, "Not a TrueType font");
                free(ttf);
            }
        } else if (f == NS2_LAYOUT) {
            size_t bn;
            const uint8_t *b = ns2_member(d, n, NS2_TEX_MEMBER, &bn);
            if (!b) { r->state[f] = NS2_BAD; note(r, f, "No textures inside"); }
            else check_items(r, f, b, bn, NS2_TEXTURES, NS2_TEXTURES_N, has_texture);
        } else {
            if (n < 4 || memcmp(d, "BARS", 4)) { r->state[f] = NS2_BAD; note(r, f, "Not a sound archive"); }
            else if (f == NS2_SYS_SND) check_items(r, f, d, n, NS2_SYS_SOUNDS, NS2_SYS_SOUNDS_N, bars_has);
            else check_items(r, f, d, n, NS2_OVL_SOUNDS, NS2_OVL_SOUNDS_N, bars_has);
        }
        free(d);
    }
    for (int f = 0; f < NS2_NFILES; f++) if (r->state[f] != NS2_OK) return false;
    return true;
}
