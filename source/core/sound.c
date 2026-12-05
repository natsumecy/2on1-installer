// See sound.h. Port of 2on1-ui twoonone/formats/bfsar.py (BFSAR, wsd_waves, fwar_files, fwav_pcm)
// and dsp.py (decode); all reads are bounds-checked.
#include <stdlib.h>
#include <string.h>
#include "sound.h"

typedef struct { const uint8_t *d; size_t n; bool bad; } R;

static uint32_t u32(R *r, size_t o) { if (o + 4 > r->n) { r->bad = true; return 0; } const uint8_t *p = r->d + o; return p[0] | p[1] << 8 | p[2] << 16 | (uint32_t)p[3] << 24; }
static int32_t i32(R *r, size_t o) { return (int32_t)u32(r, o); }
static uint16_t u16(R *r, size_t o) { if (o + 2 > r->n) { r->bad = true; return 0; } return r->d[o] | r->d[o + 1] << 8; }
static uint8_t u8(R *r, size_t o) { if (o >= r->n) { r->bad = true; return 0; } return r->d[o]; }

// reference table at o: count, then (u16 type, pad, i32 offset relative to o)
static int ref_count(R *r, size_t o) { return (int)u32(r, o); }
static size_t ref_at(R *r, size_t o, int i) { return o + i32(r, o + 8 + 8 * i); }

typedef struct { R r; size_t strg, info, file, strtab; int nstr; size_t irefs[8]; } Sar;

static bool sar_open(Sar *s, const uint8_t *d, size_t n) {
    memset(s, 0, sizeof *s);
    s->r = (R){d, n, false};
    R *r = &s->r;
    if (n < 0x40 || memcmp(d, "FSAR", 4)) return false;
    for (int i = 0; i < u16(r, 0x10); i++) {
        uint16_t id = u16(r, 0x14 + 12 * i);
        uint32_t off = u32(r, 0x18 + 12 * i);
        if (id == 0x2000) s->strg = off; else if (id == 0x2001) s->info = off; else if (id == 0x2002) s->file = off;
    }
    if (!s->strg || !s->info || !s->file) return false;
    size_t b = s->strg + 8;
    s->strtab = b + i32(r, b + 4);
    s->nstr = (int)u32(r, s->strtab);
    size_t ib = s->info + 8;
    for (int i = 0; i < 8; i++) {
        uint16_t id = u16(r, ib + 8 * i);
        if (id >= 0x2100 && id < 0x2108) s->irefs[id - 0x2100] = ib + i32(r, ib + 8 * i + 4);
    }
    return !r->bad;
}

static bool str_is(Sar *s, uint32_t idx, const char *name) {
    R *r = &s->r;
    if ((int)idx >= s->nstr) return false;
    size_t e = s->strtab + 4 + 12 * idx;
    size_t so = s->strtab + i32(r, e + 4);
    uint32_t sz = u32(r, e + 8);
    size_t len = strlen(name);
    return !r->bad && sz == len + 1 && so + len <= r->n && !memcmp(r->d + so, name, len);
}

// FGRP blocks: find file id fid's (offset, size)
static bool group_file(Sar *s, uint32_t fid, size_t *off, size_t *size) {
    R *r = &s->r;
    for (size_t g = s->file; g + 0x28 < r->n; g++) {
        if (memcmp(r->d + g, "FGRP", 4)) continue;
        size_t ib = g + u32(r, g + 0x18) + 8, fb = u32(r, g + 0x24);
        for (int i = 0; i < ref_count(r, ib); i++) {
            size_t e = ref_at(r, ib, i);
            if (u32(r, e) == fid) { *off = g + fb + 8 + i32(r, e + 8); *size = u32(r, e + 12); return !r->bad; }
        }
    }
    return false;
}

static bool file_of(Sar *s, uint32_t fid, size_t *off, size_t *size) {
    R *r = &s->r;
    size_t t = s->irefs[6];
    if (!t || (int)fid >= ref_count(r, t)) return false;
    size_t o = ref_at(r, t, fid);
    if (u16(r, o) == 0x220c) {
        size_t l = o + i32(r, o + 4);
        int32_t foff = i32(r, l + 4);
        if (foff >= 0) { *off = s->file + 8 + foff; *size = u32(r, l + 8); return !r->bad && *off + *size <= r->n; }
    }
    return group_file(s, fid, off, size) && *off + *size <= r->n;
}

// the FWAV of sound `name`: (offset, size) in the archive
static bool find_wave(Sar *s, const char *name, size_t *woff, size_t *wsize) {
    R *r = &s->r;
    size_t t = s->irefs[0];
    if (!t) return false;
    for (int i = 0; i < ref_count(r, t); i++) {
        size_t o = ref_at(r, t, i);
        uint32_t flags = u32(r, o + 0x14);
        if (!(flags & 1) || !str_is(s, u32(r, o + 0x18), name)) continue;
        if (u16(r, o + 0x0c) != 0x2202) return false;                  // not a wave sound
        uint32_t file_id = u32(r, o), wsd_index = u32(r, o + i32(r, o + 0x10));
        size_t fo, fs;
        if (!file_of(s, file_id, &fo, &fs) || memcmp(r->d + fo, "FWSD", 4)) return false;
        // FWSD: wave id table + wave sound data table
        R w = {r->d + fo, fs, false};
        size_t base = u32(&w, 0x18) + 8;
        size_t wtab = base + i32(&w, base + 4);
        size_t sd = base + i32(&w, base + 12);
        if ((int)wsd_index >= ref_count(&w, sd)) return false;
        size_t e = ref_at(&w, sd, wsd_index);
        size_t nt = e + i32(&w, e + 20);                               // note info table
        if (ref_count(&w, nt) < 1) return false;
        uint32_t widx = u32(&w, ref_at(&w, nt, 0));
        if (widx >= u32(&w, wtab)) return false;
        uint32_t warc_item = u32(&w, wtab + 4 + 8 * widx), wave = u32(&w, wtab + 8 + 8 * widx);
        if (w.bad) return false;
        // wave archive -> FWAR -> FWAV #wave
        size_t wt = s->irefs[3];
        uint32_t wi = warc_item & 0xffffff;
        if (!wt || (int)wi >= ref_count(r, wt)) return false;
        size_t ao, as;
        if (!file_of(s, u32(r, ref_at(r, wt, wi)), &ao, &as) || memcmp(r->d + ao, "FWAR", 4)) return false;
        R a = {r->d + ao, as, false};
        size_t ib = u32(&a, 0x18), fb = u32(&a, 0x24);
        if (wave >= u32(&a, ib + 8)) return false;
        *woff = ao + fb + 8 + i32(&a, ib + 12 + 12 * wave + 4);
        *wsize = u32(&a, ib + 12 + 12 * wave + 8);
        return !a.bad && *woff + *wsize <= r->n;
    }
    return false;
}

static void dsp_decode(const uint8_t *data, size_t dn, const int16_t *coefs, size_t ns, int16_t *out) {
    int h1 = 0, h2 = 0;
    size_t n = 0, p = 0;
    while (n < ns && p < dn) {
        int hdr = data[p++];
        int scale = 1 << (hdr & 0xf), c1 = coefs[2 * (hdr >> 4)], c2 = coefs[2 * (hdr >> 4) + 1];
        for (int k = 0; k < 14 && n < ns; k++) {
            if (p + k / 2 >= dn) return;
            int b = data[p + k / 2];
            int nib = k % 2 == 0 ? b >> 4 : b & 0xf;
            if (nib >= 8) nib -= 16;
            int s = (((nib * scale) << 11) + 1024 + c1 * h1 + c2 * h2) >> 11;
            s = s < -32768 ? -32768 : s > 32767 ? 32767 : s;
            out[n++] = (int16_t)s;
            h2 = h1; h1 = s;
        }
        p += 7;
    }
}

// FWAV -> channels (up to 2) of native samples
static bool fwav(const uint8_t *b, size_t n, int16_t *ch[2], int *nch, uint32_t *rate, size_t *frames) {
    R r = {b, n, false};
    if (n < 0x40 || memcmp(b, "FWAV", 4)) return false;
    size_t info = u32(&r, 0x18), data = u32(&r, 0x24);
    int enc = u8(&r, info + 8);
    *rate = u32(&r, info + 0x0c);
    size_t ns = u32(&r, info + 0x14);                                  // loop end = sample count
    size_t tab = info + 0x1c;
    int c = ref_count(&r, tab);
    if (r.bad || c < 1 || ns == 0 || ns > 48000 * 20) return false;
    *nch = c > 2 ? 2 : c;
    *frames = ns;
    for (int i = 0; i < *nch; i++) {
        size_t ci = tab + i32(&r, tab + 8 + 8 * i);
        size_t so = data + 8 + i32(&r, ci + 4);
        ch[i] = calloc(ns, 2);
        if (!ch[i] || so > n) return false;
        if (enc == 2) {
            size_t ai = ci + i32(&r, ci + 12);
            int16_t coefs[16];
            for (int k = 0; k < 16; k++) coefs[k] = (int16_t)u16(&r, ai + 2 * k);
            dsp_decode(b + so, n - so, coefs, ns, ch[i]);
        } else if (enc == 1) {
            for (size_t k = 0; k < ns; k++) ch[i][k] = (int16_t)u16(&r, so + 2 * k);
        } else {
            for (size_t k = 0; k < ns; k++) ch[i][k] = (int16_t)((int8_t)u8(&r, so + k) * 256);
        }
    }
    return !r.bad;
}

static bool decode(const uint8_t *d, size_t n, const char *name, int16_t *ch[2], int *nch, uint32_t *rate, size_t *frames) {
    Sar s;
    size_t wo, ws;
    ch[0] = ch[1] = NULL;
    if (!sar_open(&s, d, n) || !find_wave(&s, name, &wo, &ws)) return false;
    if (fwav(d + wo, ws, ch, nch, rate, frames)) return true;
    free(ch[0]); free(ch[1]);
    return false;
}

bool snd_decode_native(const uint8_t *d, size_t n, const char *name, int16_t **pcm, uint32_t *rate, size_t *frames) {
    int16_t *ch[2]; int nch;
    if (!decode(d, n, name, ch, &nch, rate, frames)) return false;
    free(ch[1]);
    *pcm = ch[0];
    return true;
}

bool snd_decode48(const uint8_t *d, size_t n, const char *name, int16_t **pcm, size_t *frames) {
    int16_t *ch[2]; int nch; uint32_t rate; size_t ns;
    if (!decode(d, n, name, ch, &nch, &rate, &ns) || !rate) return false;
    size_t out = (size_t)((uint64_t)ns * 48000 / rate);
    int16_t *o = malloc(out * 4 + 4);
    if (!o) { free(ch[0]); free(ch[1]); return false; }
    for (size_t i = 0; i < out; i++) {                                  // linear resampling
        double t = (double)i * rate / 48000;
        size_t k = (size_t)t;
        double f = t - k;
        for (int c = 0; c < 2; c++) {
            int16_t *src = ch[nch > 1 ? c : 0];
            int a = src[k < ns ? k : ns - 1], b = src[k + 1 < ns ? k + 1 : ns - 1];
            o[2 * i + c] = (int16_t)(a + (b - a) * f);
        }
    }
    free(ch[0]); free(ch[1]);
    *pcm = o;
    *frames = out;
    return true;
}
