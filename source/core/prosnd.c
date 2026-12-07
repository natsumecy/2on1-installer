// See prosnd.h. Port of 2on1-ui twoonone/patches/sounds.py (slots, replace_waves,
// mute_mypage_startup, overlay_raw), formats/bfsar.py (wsd_waves, fwar_files, rebuild_fwar,
// fwav_pcm, fwav_from_bwav, loudness, match_gain), formats/bars.py and formats/dsp.py.
// Same arithmetic as numpy (float64, round half to even, no fused multiply-add: build with
// -ffp-contract=off), so the output is byte-identical to the PC build. All reads are bounds-checked.
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include "prosnd.h"
#include "prosnd_tables.h"

#define MAXCH 2
#define WIN 480

typedef struct { const uint8_t *d; size_t n; bool bad; } R;

static uint8_t u8(R *r, size_t o) { if (o >= r->n) { r->bad = true; return 0; } return r->d[o]; }
static uint16_t u16(R *r, size_t o) { if (o + 2 > r->n || o + 2 < o) { r->bad = true; return 0; } return r->d[o] | r->d[o + 1] << 8; }
static uint32_t u32(R *r, size_t o) {
    if (o + 4 > r->n || o + 4 < o) { r->bad = true; return 0; }
    const uint8_t *p = r->d + o;
    return p[0] | p[1] << 8 | p[2] << 16 | (uint32_t)p[3] << 24;
}
static int32_t i32(R *r, size_t o) { return (int32_t)u32(r, o); }
static void w16(uint8_t *p, uint16_t v) { p[0] = v; p[1] = v >> 8; }
static void w32(uint8_t *p, uint32_t v) { p[0] = v; p[1] = v >> 8; p[2] = v >> 16; p[3] = v >> 24; }
static size_t align(size_t v, size_t a) { return (v + a - 1) / a * a; }

static int ref_count(R *r, size_t o) { return (int)u32(r, o); }
static size_t ref_at(R *r, size_t o, int i) { return o + i32(r, o + 8 + 8 * (size_t)i); }

// ---- DSP-ADPCM ---------------------------------------------------------------------------------

static bool dsp_decode(const uint8_t *data, size_t dn, const int16_t *coefs, size_t ns, int32_t *out) {
    int64_t h1 = 0, h2 = 0;
    size_t n = 0, p = 0;
    while (n < ns) {
        if (p >= dn) return false;
        int hdr = data[p++];
        if (hdr >> 4 >= 8) return false;                               // 8 predictors
        int64_t scale = 1 << (hdr & 0xf), c1 = coefs[2 * (hdr >> 4)], c2 = coefs[2 * (hdr >> 4) + 1];
        for (int k = 0; k < 14 && n < ns; k++) {
            if (p + k / 2 >= dn) return false;
            int b = data[p + k / 2];
            int64_t nib = k % 2 == 0 ? b >> 4 : b & 0xf;
            if (nib >= 8) nib -= 16;
            int64_t s = (nib * scale * 2048 + 1024 + c1 * h1 + c2 * h2) >> 11;
            s = s < -32768 ? -32768 : s > 32767 ? 32767 : s;
            out[n++] = (int32_t)s;
            h2 = h1; h1 = s;
        }
        p += 7;
    }
    return true;
}

// dsp.encode: per frame, brute force over 8 predictors x 12 scales, least squared error (first wins)
static void dsp_encode(const int64_t *pcm, size_t n, const int16_t *coefs, uint8_t *out) {
    size_t nf = (n + 13) / 14;
    int64_t h1 = 0, h2 = 0;
    for (size_t f = 0; f < nf; f++) {
        int64_t fr[14];
        for (int k = 0; k < 14; k++) fr[k] = f * 14 + k < n ? pcm[f * 14 + k] : 0;
        int best = -1;
        int64_t best_err = 0, best_h1 = 0, best_h2 = 0, best_nib[14] = {0};
        for (int j = 0; j < 96; j++) {
            int P = j / 12, S = j % 12;
            int64_t c1 = coefs[2 * P], c2 = coefs[2 * P + 1], sc = (int64_t)1 << S;
            int64_t a1 = h1, a2 = h2, err = 0, nib[14];
            for (int k = 0; k < 14; k++) {
                int64_t pred = c1 * a1 + c2 * a2;
                double qd = nearbyint((double)(fr[k] * 2048 - pred - 1024) / (double)(sc * 2048));
                int64_t q = qd < -8 ? -8 : qd > 7 ? 7 : (int64_t)qd;
                int64_t s = (q * sc * 2048 + 1024 + pred) >> 11;
                s = s < -32768 ? -32768 : s > 32767 ? 32767 : s;
                nib[k] = q;
                err += (s - fr[k]) * (s - fr[k]);
                a2 = a1; a1 = s;
            }
            if (best < 0 || err < best_err) {
                best = j; best_err = err; best_h1 = a1; best_h2 = a2;
                memcpy(best_nib, nib, sizeof nib);
            }
        }
        uint8_t *o = out + f * 8;
        o[0] = (uint8_t)((best / 12) << 4 | (best % 12));
        for (int k = 0; k < 14; k += 2) o[1 + k / 2] = (uint8_t)((best_nib[k] & 0xf) << 4 | (best_nib[k + 1] & 0xf));
        h1 = best_h1; h2 = best_h2;
    }
}

// ---- decoded audio + loudness ------------------------------------------------------------------

typedef struct { int nch; size_t len[MAXCH]; int32_t *ch[MAXCH]; uint32_t rate; } Pcm;

static void pcm_free(Pcm *p) { for (int i = 0; i < MAXCH; i++) { free(p->ch[i]); p->ch[i] = NULL; } }

// max short-term RMS (480 samples) over all channels
static double loudness(const Pcm *p) {
    double best = 0;
    for (int c = 0; c < p->nch; c++) {
        size_t n = p->len[c] < WIN ? WIN : p->len[c];
        double *cs = malloc((n + 1) * sizeof *cs);
        if (!cs) return -1;
        cs[0] = 0;
        for (size_t i = 0; i < n; i++) {
            double v = i < p->len[c] ? (double)p->ch[c][i] : 0.0;
            cs[i + 1] = cs[i] + v * v;
        }
        double m = -INFINITY;
        for (size_t i = 0; i + WIN <= n; i++) {
            double d = cs[i + WIN] - cs[i];
            if (d > m) m = d;
        }
        free(cs);
        double l = sqrt(m / WIN);
        if (l > best) best = l;
    }
    return best;
}

// sounds.TRIM: extra gain for a successor sound, so it keeps its level relative to the others
static double trim(const char *ns2) {
    for (int i = 0; i < PROSND_TRIM_N; i++)
        if (!strcmp(PROSND_TRIM[i].ns2, ns2)) return PROSND_TRIM[i].gain;
    return 1.0;
}

static double match_gain(const Pcm *ref, const Pcm *nw, double tol_db) {
    double ln = loudness(nw);
    double g = loudness(ref) / (ln > 1e-6 ? ln : 1e-6);
    double pk = 0;
    for (int c = 0; c < nw->nch; c++)
        for (size_t i = 0; i < nw->len[c]; i++) {
            double a = fabs((double)nw->ch[c][i]);
            if (a > pk) pk = a;
        }
    double cap = 32000.0 / (pk > 1.0 ? pk : 1.0);
    if (cap < g) g = cap;
    return fabs(20 * log10(g)) < tol_db ? 1.0 : g;
}

static int64_t round_clip(double v) {
    double r = nearbyint(v);
    return r < -32768 ? -32768 : r > 32767 ? 32767 : (int64_t)r;
}

// ---- successor archive (BARS / BWAV) -----------------------------------------------------------

// bars.amta_name: the AMTA block without trailing NULs, after its last NUL
static bool amta_is(R *r, uint32_t o, const char *name) {
    if ((size_t)o + 12 > r->n || memcmp(r->d + o, "AMTA", 4)) return false;
    uint32_t size = u32(r, o + 8);
    if (size > r->n - o) size = (uint32_t)(r->n - o);
    size_t end = size, start;
    while (end && r->d[o + end - 1] == 0) end--;
    start = end;
    while (start && r->d[o + start - 1] != 0) start--;
    size_t len = strlen(name);
    return end - start == len && !memcmp(r->d + o + start, name, len);
}

// bars.by_name(d)[name]['wav'] (a later entry of the same name wins, as in the dict)
static bool bars_wav(R *b, const char *name, size_t *wav) {
    if (b->n < 0x10 || memcmp(b->d, "BARS", 4)) return false;
    uint32_t cnt = u32(b, 0x0c);
    size_t p = 0x10 + 4 * (size_t)cnt;
    bool found = false;
    for (uint32_t i = 0; i < cnt && !b->bad; i++)
        if (amta_is(b, u32(b, p + 8 * i), name)) { *wav = u32(b, p + 8 * i + 4); found = true; }
    return found && !b->bad;
}

typedef struct { int nch, codec; uint32_t rate, samples[MAXCH]; int16_t coefs[MAXCH][16]; size_t off[MAXCH]; } Bwav;

static bool bwav_info(R *b, size_t o, Bwav *w) {
    if (o + 0x10 > b->n || memcmp(b->d + o, "BWAV", 4)) return false;
    w->nch = u16(b, o + 0x0e);
    if (w->nch < 1 || w->nch > MAXCH) return false;
    for (int c = 0; c < w->nch; c++) {
        size_t p = o + 0x10 + 0x4c * (size_t)c;
        int codec = u16(b, p);
        uint32_t rate = u32(b, p + 4);
        if (c == 0) { w->codec = codec; w->rate = rate; }
        w->samples[c] = u32(b, p + 8);
        for (int k = 0; k < 16; k++) w->coefs[c][k] = (int16_t)u16(b, p + 0x10 + 2 * k);
        w->off[c] = u32(b, p + 0x30);
    }
    return !b->bad;
}

static bool bwav_pcm(R *b, size_t o, Pcm *p) {
    Bwav w;
    memset(p, 0, sizeof *p);
    if (!bwav_info(b, o, &w)) return false;
    p->nch = w.nch; p->rate = w.rate;
    for (int c = 0; c < w.nch; c++) {
        size_t ns = w.samples[c], at = o + w.off[c];
        if (ns > 48000 * 60 || at > b->n) goto fail;
        p->len[c] = ns;
        p->ch[c] = malloc((ns ? ns : 1) * sizeof(int32_t));
        if (!p->ch[c]) goto fail;
        if (w.codec == 1) { if (!dsp_decode(b->d + at, b->n - at, w.coefs[c], ns, p->ch[c])) goto fail; }
        else {
            if (at + 2 * ns > b->n) goto fail;
            for (size_t i = 0; i < ns; i++) p->ch[c][i] = (int16_t)(b->d[at + 2 * i] | b->d[at + 2 * i + 1] << 8);
        }
    }
    return true;
fail:
    pcm_free(p);
    return false;
}

typedef struct { uint8_t *d; size_t n; } Blob;

// bfsar.fwav_from_bwav: DSP passed through or PCM16; re-encoded when gain != 1
static bool fwav_from_bwav(R *b, size_t o, double gain, bool loop, Blob *out) {
    Bwav w;
    if (!bwav_info(b, o, &w)) return false;
    size_t n = w.samples[0];
    if (n > 48000 * 60) return false;                                   // successor sounds are short
    int enc = w.codec == 1 ? 2 : 1, nc = w.nch;
    size_t ln = enc == 2 ? align(n, 14) / 14 * 8 : 2 * n;
    uint8_t *blob[MAXCH] = {0};
    bool ok = false;
    uint8_t *f = NULL;
    for (int c = 0; c < nc; c++) {
        size_t at = o + w.off[c];
        if (at > b->n || ln > b->n - at || !(blob[c] = malloc(ln ? ln : 1))) goto done;
        memcpy(blob[c], b->d + at, ln);
        if (gain != 1.0) {
            int64_t *p = malloc((n ? n : 1) * sizeof *p);
            if (!p) goto done;
            if (enc == 2) {
                int32_t *dec = malloc((n ? n : 1) * sizeof *dec);
                if (!dec || !dsp_decode(blob[c], ln, w.coefs[c], n, dec)) { free(dec); free(p); goto done; }
                for (size_t i = 0; i < n; i++) p[i] = round_clip((double)dec[i] * gain);
                free(dec);
                dsp_encode(p, n, w.coefs[c], blob[c]);
            } else {
                for (size_t i = 0; i < n; i++) p[i] = round_clip((double)(int16_t)(blob[c][2 * i] | blob[c][2 * i + 1] << 8) * gain);
                for (size_t i = 0; i < n; i++) w16(blob[c] + 2 * i, (uint16_t)(int16_t)p[i]);
            }
            free(p);
        }
    }
    {
        size_t tab = 0x1c, ci0 = 4 + 8 * (size_t)nc, ad0 = ci0 + 0x14 * (size_t)nc;
        size_t info_len = align(tab + ad0 + (enc == 2 ? 0x2e * (size_t)nc : 0), 0x20);
        size_t soffs[MAXCH], so = 0x38;
        for (int c = 0; c < nc; c++) { soffs[c] = so; so = align(so + 8 + ln, 0x20) - 8; }
        size_t data_len = 8 + so, total = 0x40 + info_len + data_len;
        if (!(f = calloc(1, total))) goto done;
        uint8_t *h = f, *info = f + 0x40, *data = f + 0x40 + info_len;
        memcpy(h, "FWAV", 4); w16(h + 4, 0xfeff); w16(h + 6, 0x40); w32(h + 8, 0x00010200);
        w32(h + 12, (uint32_t)total); w16(h + 16, 2);
        w16(h + 0x14, 0x7000); w32(h + 0x18, 0x40); w32(h + 0x1c, (uint32_t)info_len);
        w16(h + 0x20, 0x7001); w32(h + 0x24, (uint32_t)(0x40 + info_len)); w32(h + 0x28, (uint32_t)data_len);
        memcpy(info, "INFO", 4); w32(info + 4, (uint32_t)info_len);
        info[8] = (uint8_t)enc; info[9] = loop ? 1 : 0;
        w32(info + 12, w.rate); w32(info + 16, 0); w32(info + 20, (uint32_t)n); w32(info + 24, 0);
        w32(info + tab, (uint32_t)nc);
        for (int c = 0; c < nc; c++) {
            w16(info + tab + 4 + 8 * c, 0x7100); w32(info + tab + 8 + 8 * c, (uint32_t)(ci0 + 0x14 * c));
            uint8_t *ci = info + tab + ci0 + 0x14 * c;
            w16(ci, 0x1f00); w32(ci + 4, (uint32_t)soffs[c]);
            if (enc == 2) {
                size_t adp = tab + ad0 + 0x2e * c;
                w16(ci + 8, 0x0300); w32(ci + 12, (uint32_t)(int32_t)(adp - (tab + ci0 + 0x14 * c))); w32(ci + 16, 0);
                uint8_t *a = info + adp;
                for (int k = 0; k < 16; k++) w16(a + 2 * k, (uint16_t)w.coefs[c][k]);
                w16(a + 32, ln ? blob[c][0] : 0);
                w16(a + 38, loop && ln ? blob[c][0] : 0);
            } else {
                w16(ci + 8, 0); w32(ci + 12, (uint32_t)-1); w32(ci + 16, 0);
            }
        }
        memcpy(data, "DATA", 4); w32(data + 4, (uint32_t)data_len);
        for (int c = 0; c < nc; c++) memcpy(data + 8 + soffs[c], blob[c], ln);
        out->d = f; out->n = total;
        f = NULL;
        ok = true;
    }
done:
    for (int c = 0; c < MAXCH; c++) free(blob[c]);
    free(f);
    return ok;
}

// ---- first-generation archive (BFSAR / FWSD / FWAR / FWAV) -------------------------------------

typedef struct { R r; size_t file, strtab; int nstr; size_t irefs[8]; } Sar;

static bool sar_open(Sar *s, const uint8_t *d, size_t n) {
    memset(s, 0, sizeof *s);
    s->r = (R){d, n, false};
    R *r = &s->r;
    size_t strg = 0, info = 0;
    if (n < 0x40 || memcmp(d, "FSAR", 4)) return false;
    for (int i = 0; i < u16(r, 0x10); i++) {
        uint16_t id = u16(r, 0x14 + 12 * i);
        uint32_t off = u32(r, 0x18 + 12 * i);
        if (id == 0x2000) strg = off; else if (id == 0x2001) info = off; else if (id == 0x2002) s->file = off;
    }
    if (!strg || !info || !s->file) return false;
    s->strtab = strg + 8 + i32(r, strg + 8 + 4);
    s->nstr = (int)u32(r, s->strtab);
    size_t ib = info + 8;
    for (int i = 0; i < 8; i++) {
        uint16_t id = u16(r, ib + 8 * i);
        if (id >= 0x2100 && id < 0x2108) s->irefs[id - 0x2100] = ib + i32(r, ib + 8 * i + 4);
    }
    return !r->bad;
}

// name of string #idx equals name
static bool str_is(Sar *s, uint32_t idx, const char *name) {
    R *r = &s->r;
    if ((int)idx >= s->nstr) return false;
    size_t e = s->strtab + 4 + 12 * (size_t)idx;
    size_t so = s->strtab + i32(r, e + 4);
    uint32_t sz = u32(r, e + 8);
    size_t len = strlen(name);
    return !r->bad && sz == len + 1 && so + len <= r->n && !memcmp(r->d + so, name, len);
}

static bool group_file(Sar *s, uint32_t fid, size_t *off, size_t *size) {
    R *r = &s->r;
    for (size_t g = s->file; g + 0x28 < r->n; g++) {
        if (memcmp(r->d + g, "FGRP", 4)) continue;
        size_t ib = g + u32(r, g + 0x18) + 8, fb = u32(r, g + 0x24);
        for (int i = 0; i < ref_count(r, ib) && !r->bad; i++) {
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

// sounds.py _warc: the first file (id < 64) that is a wave archive
static bool first_warc(Sar *s, size_t *off, size_t *size) {
    for (uint32_t i = 0; i < 64; i++)
        if (file_of(s, i, off, size) && *size >= 4 && !memcmp(s->r.d + *off, "FWAR", 4)) return true;
    return false;
}

typedef struct { uint32_t warc, wave; } WaveRef;

// bfsar.wsd_waves: FWSD wave sound #index -> its waves (up to max)
static int wsd_waves(const uint8_t *fw, size_t fn, uint32_t index, WaveRef *out, int max) {
    R b = {fw, fn, false};
    if (fn < 0x20 || memcmp(fw, "FWSD", 4)) return -1;
    size_t base = u32(&b, 0x18) + 8;
    size_t wtab = base + i32(&b, base + 4), sdt = base + i32(&b, base + 12);
    uint32_t nw = u32(&b, wtab);
    if ((int)index >= ref_count(&b, sdt)) return -1;
    size_t o = ref_at(&b, sdt, index);
    size_t nt = o + i32(&b, o + 20);
    int k = ref_count(&b, nt);
    if (b.bad || k > max) return -1;
    for (int j = 0; j < k; j++) {
        uint32_t idx = u32(&b, nt + i32(&b, nt + 8 + 8 * (size_t)j));
        if (idx >= nw) return -1;
        out[j].warc = u32(&b, wtab + 4 + 8 * (size_t)idx);
        out[j].wave = u32(&b, wtab + 8 + 8 * (size_t)idx);
    }
    return b.bad ? -1 : k;
}

typedef struct { size_t off, size; } Span;

// bfsar.fwar_files: the FWAVs of a wave archive (offsets relative to the archive)
static int fwar_files(const uint8_t *w, size_t wn, Span **out) {
    R r = {w, wn, false};
    if (wn < 0x28 || memcmp(w, "FWAR", 4)) return -1;
    size_t ib = u32(&r, 0x18), fb = u32(&r, 0x24);
    uint32_t cnt = u32(&r, ib + 8);
    if (r.bad || cnt == 0 || cnt > 65536) return -1;
    Span *s = malloc(cnt * sizeof *s);
    if (!s) return -1;
    for (uint32_t i = 0; i < cnt; i++) {
        s[i].off = fb + 8 + i32(&r, ib + 12 + 12 * (size_t)i + 4);
        s[i].size = u32(&r, ib + 12 + 12 * (size_t)i + 8);
        if (s[i].off > wn || s[i].size > wn - s[i].off) r.bad = true;
    }
    if (r.bad) { free(s); return -1; }
    *out = s;
    return (int)cnt;
}

// bfsar.fwav_pcm: decoded channels (loop end = sample count)
typedef struct { int enc, nch; uint32_t samples; size_t off[MAXCH], adpcm[MAXCH]; } FwavHdr;

static bool fwav_hdr(const uint8_t *b, size_t n, FwavHdr *h) {
    R r = {b, n, false};
    if (n < 0x40 || memcmp(b, "FWAV", 4)) return false;
    size_t info = u32(&r, 0x18), data = u32(&r, 0x24);
    h->enc = u8(&r, info + 8);
    h->samples = u32(&r, info + 0x14);
    size_t tab = info + 0x1c;
    h->nch = ref_count(&r, tab);
    if (r.bad || h->nch < 1 || h->nch > MAXCH) return false;
    for (int c = 0; c < h->nch; c++) {
        size_t ci = tab + i32(&r, tab + 8 + 8 * (size_t)c);
        h->off[c] = data + 8 + i32(&r, ci + 4);
        h->adpcm[c] = ci + i32(&r, ci + 12);
    }
    return !r.bad;
}

static bool fwav_loop(const uint8_t *b, size_t n, bool *loop) {
    R r = {b, n, false};
    if (n < 0x40 || memcmp(b, "FWAV", 4)) return false;
    *loop = u8(&r, u32(&r, 0x18) + 9) != 0;
    return !r.bad;
}

static bool fwav_pcm(const uint8_t *b, size_t n, Pcm *p) {
    FwavHdr h;
    R r = {b, n, false};
    memset(p, 0, sizeof *p);
    if (!fwav_hdr(b, n, &h) || h.samples > 48000 * 60) return false;
    p->nch = h.nch;
    for (int c = 0; c < h.nch; c++) {
        size_t ns = h.samples, so = h.off[c];
        p->len[c] = ns;
        if (so > n || !(p->ch[c] = malloc((ns ? ns : 1) * sizeof(int32_t)))) goto fail;
        if (h.enc == 2) {
            int16_t coefs[16];
            for (int k = 0; k < 16; k++) coefs[k] = (int16_t)u16(&r, h.adpcm[c] + 2 * k);
            if (r.bad || !dsp_decode(b + so, n - so, coefs, ns, p->ch[c])) goto fail;
        } else if (h.enc == 1) {
            if (so + 2 * ns > n) goto fail;
            for (size_t i = 0; i < ns; i++) p->ch[c][i] = (int16_t)(b[so + 2 * i] | b[so + 2 * i + 1] << 8);
        } else {
            if (so + ns > n) goto fail;
            for (size_t i = 0; i < ns; i++) p->ch[c][i] = (int32_t)(int8_t)b[so + i] * 256;
        }
    }
    return true;
fail:
    pcm_free(p);
    return false;
}

// bfsar.rebuild_fwar into out (same length as war); rep[i].d NULL keeps wave i
static bool rebuild_fwar(const uint8_t *war, size_t wn, const Span *files, int cnt, const Blob *rep, uint8_t *out) {
    R r = {war, wn, false};
    size_t ib = u32(&r, 0x18), fb = u32(&r, 0x24);
    if (r.bad || files[0].off > wn) return false;
    memset(out, 0, wn);
    memcpy(out, war, files[0].off);
    size_t len = files[0].off;
    for (int i = 0; i < cnt; i++) {
        const uint8_t *b = rep[i].d ? rep[i].d : war + files[i].off;
        size_t bn = rep[i].d ? rep[i].n : files[i].size;
        size_t pos = align(len, 0x20);
        if (pos + bn > wn || ib + 12 + 12 * (size_t)i + 12 > files[0].off) return false;
        w32(out + ib + 12 + 12 * i + 4, (uint32_t)(pos - (fb + 8)));
        w32(out + ib + 12 + 12 * i + 8, (uint32_t)bn);
        memcpy(out + pos, b, bn);
        len = pos + bn;
    }
    return true;
}

// ---- sounds.py ---------------------------------------------------------------------------------

// wave slot -> successor sound (has[] marks slots in the table; ns2 NULL = silence)
typedef struct { int cnt; bool *has; const char **ns2; } Slots;

static bool slot_set(Slots *t, uint32_t wi, const char *ns2) {
    if ((int)wi >= t->cnt) return false;
    if (t->has[wi] && !(t->ns2[wi] == ns2 || (t->ns2[wi] && ns2 && !strcmp(t->ns2[wi], ns2)))) return false;
    t->has[wi] = true;
    t->ns2[wi] = ns2;
    return true;
}

// sounds.slots: wave slots of the stock archive's sounds named in the table
static bool slots(Sar *s, const ProSndMap *map, int nmap, Slots *t, const char **why) {
    R *r = &s->r;
    size_t st = s->irefs[0];
    bool *seen = calloc(nmap, 1);
    if (!st || !seen) { free(seen); *why = "HOME sound archive not readable"; return false; }
    for (int i = 0; i < ref_count(r, st) && !r->bad; i++) {
        size_t o = ref_at(r, st, i);
        if (!(u32(r, o + 0x14) & 1)) continue;
        uint32_t name = u32(r, o + 0x18);
        int m = -1;
        for (int k = 0; k < nmap && m < 0; k++) if (str_is(s, name, map[k].ns1)) m = k;
        if (m < 0 || u16(r, o + 0x0c) != 0x2202) continue;
        seen[m] = true;
        uint32_t wsd = u32(r, o + i32(r, o + 0x10));
        size_t fo, fs;
        WaveRef w[16];
        int k = file_of(s, u32(r, o), &fo, &fs) ? wsd_waves(r->d + fo, fs, wsd, w, 16) : -1;
        if (k < 0) { free(seen); *why = "sound archive: unexpected wave sound"; return false; }
        for (int j = 0; j < k; j++)
            if ((w[j].warc & 0xffffff) || !slot_set(t, w[j].wave, map[m].ns2)) {
                free(seen); *why = "sound archive: unexpected wave layout"; return false;
            }
    }
    for (int k = 0; k < nmap; k++) {
        bool optional = false;                     // sounds.OPTIONAL: some firmware versions lack them
        for (int q = 0; q < PROSND_OPTIONAL_N; q++) optional |= !strcmp(map[k].ns1, PROSND_OPTIONAL[q]);
        if (!seen[k] && !optional) { free(seen); *why = "sound archive: a sound is missing (other firmware?)"; return false; }
    }
    free(seen);
    return !r->bad;
}

static void blobs_free(Blob *b, int n) { for (int i = 0; i < n; i++) free(b[i].d); free(b); }

// sounds.replace_waves on data (a copy of stock, same layout), in place
static bool replace_waves(uint8_t *data, const uint8_t *stock, size_t n, const Slots *t, R *bars, const char **why) {
    Sar sd, ss;
    size_t co, cs, so, ssz;
    if (!sar_open(&sd, data, n) || !sar_open(&ss, stock, n) || !first_warc(&sd, &co, &cs) || !first_warc(&ss, &so, &ssz)) {
        *why = "sound archive not readable"; return false;
    }
    Span *wf = NULL, *sf = NULL;
    int wc = fwar_files(data + co, cs, &wf), sc = fwar_files(stock + so, ssz, &sf);
    Blob *rep = wc > 0 ? calloc(wc, sizeof *rep) : NULL;
    uint8_t *nw = malloc(cs);
    bool ok = false;
    if (wc < t->cnt || sc < t->cnt || !rep || !nw) { *why = "sound archive: unexpected wave archive"; goto done; }
    size_t silence;
    if (!bars_wav(bars, PROSND_SILENCE_SOURCE, &silence)) { *why = "a Switch 2 sound is missing"; goto done; }
    for (int wi = 0; wi < t->cnt; wi++) {
        if (!t->has[wi]) continue;
        bool loop;
        if (!fwav_loop(data + co + wf[wi].off, wf[wi].size, &loop)) { *why = "sound archive: bad wave"; goto done; }
        if (!t->ns2[wi]) {
            if (!fwav_from_bwav(bars, silence, 0.0, loop, &rep[wi])) { *why = "Switch 2 sound not readable"; goto done; }
            continue;
        }
        size_t wav;
        Pcm ref, nwp;
        if (!bars_wav(bars, t->ns2[wi], &wav)) { *why = "a Switch 2 sound is missing"; goto done; }
        if (!fwav_pcm(stock + so + sf[wi].off, sf[wi].size, &ref)) { *why = "stock wave not readable"; goto done; }
        if (!bwav_pcm(bars, wav, &nwp)) { pcm_free(&ref); *why = "Switch 2 sound not readable"; goto done; }
        double g = match_gain(&ref, &nwp, 1.0) * trim(t->ns2[wi]);
        pcm_free(&ref); pcm_free(&nwp);
        if (!fwav_from_bwav(bars, wav, g, loop, &rep[wi])) { *why = "Switch 2 sound not readable"; goto done; }
    }
    if (!rebuild_fwar(data + co, cs, wf, wc, rep, nw)) { *why = "the new sounds do not fit the archive"; goto done; }
    memcpy(data + co, nw, cs);
    ok = true;
done:
    free(wf); free(sf); free(nw);
    if (rep) blobs_free(rep, wc);
    return ok;
}

static bool slots_new(const uint8_t *stock, size_t n, Slots *t) {
    Sar s;
    size_t o, sz;
    Span *f;
    memset(t, 0, sizeof *t);
    if (!sar_open(&s, stock, n) || !first_warc(&s, &o, &sz) || (t->cnt = fwar_files(stock + o, sz, &f)) <= 0) return false;
    free(f);
    t->has = calloc(t->cnt, 1);
    t->ns2 = calloc(t->cnt, sizeof *t->ns2);
    return t->has && t->ns2;
}

static void slots_free(Slots *t) { free(t->has); free(t->ns2); }

static bool by_name(uint8_t *data, const uint8_t *stock, size_t n, const ProSndMap *map, int nmap, R *bars, const char **why) {
    Slots t;
    Sar s;
    bool ok = slots_new(stock, n, &t) && sar_open(&s, stock, n) && slots(&s, map, nmap, &t, why) &&
              replace_waves(data, stock, n, &t, bars, why);
    if (!ok && !*why) *why = "sound archive not readable";
    slots_free(&t);
    return ok;
}

bool prosnd_qlaunch(const uint8_t *stock, size_t n, const uint8_t *sys_bars, size_t bn, uint8_t **out, const char **why) {
    R bars = {sys_bars, bn, false};
    uint8_t *d = malloc(n);
    *why = NULL;
    if (!d) { *why = "out of memory"; return false; }
    memcpy(d, stock, n);
    if (!by_name(d, stock, n, PROSND_QLAUNCH, PROSND_QLAUNCH_N, &bars, why) ||
        !by_name(d, stock, n, PROSND_QLAUNCH2, PROSND_QLAUNCH2_N, &bars, why)) { free(d); return false; }
    *out = d;
    return true;
}

// sounds.mute_mypage_startup: the user page's own opening sounds silenced in place
static bool mute_startup(uint8_t *out, const uint8_t *d, size_t n) {
    Sar s;
    if (!sar_open(&s, d, n)) return false;
    R *r = &s.r;
    size_t wt = s.irefs[3], st = s.irefs[0];
    if (!wt || !st) return false;
    for (int i = 0; i < ref_count(r, st) && !r->bad; i++) {
        size_t o = ref_at(r, st, i);
        if (!(u32(r, o + 0x14) & 1)) continue;
        bool hit = false;
        for (int k = 0; k < PROSND_MYPAGE_STARTUP_N; k++) hit |= str_is(&s, u32(r, o + 0x18), PROSND_MYPAGE_STARTUP[k]);
        if (!hit) continue;
        uint32_t wsd = u32(r, o + i32(r, o + 0x10));
        size_t fo, fs;
        WaveRef w[16];
        int k = file_of(&s, u32(r, o), &fo, &fs) ? wsd_waves(d + fo, fs, wsd, w, 16) : -1;
        if (k < 0) return false;
        for (int j = 0; j < k; j++) {
            uint32_t wa = w[j].warc & 0xffffff;
            size_t ao, as;
            Span *files;
            if ((int)wa >= ref_count(r, wt) || !file_of(&s, u32(r, ref_at(r, wt, wa)), &ao, &as)) return false;
            int cnt = fwar_files(d + ao, as, &files);
            if (cnt <= 0) return false;
            if (w[j].wave >= (uint32_t)cnt) { free(files); return false; }
            size_t fwo = ao + files[w[j].wave].off, fwn = files[w[j].wave].size;
            free(files);
            FwavHdr h;
            if (!fwav_hdr(d + fwo, fwn, &h)) return false;
            for (int c = 0; c < h.nch; c++) {
                size_t len = h.enc == 2 ? (h.samples + 13) / 14 * 8 : (h.enc == 1 ? 2 : 1) * (size_t)h.samples;
                if (h.off[c] + len > fwn) return false;
                memset(out + fwo + h.off[c], 0, len);
                if (h.enc == 2) {
                    if (h.adpcm[c] + 38 > fwn) return false;
                    memset(out + fwo + h.adpcm[c] + 32, 0, 6);
                }
            }
        }
    }
    return !r->bad;
}

bool prosnd_mypage(const uint8_t *stock, size_t n, const uint8_t *sys_bars, size_t bn, uint8_t **out, const char **why) {
    R bars = {sys_bars, bn, false};
    uint8_t *d = malloc(n);
    *why = NULL;
    if (!d) { *why = "out of memory"; return false; }
    memcpy(d, stock, n);
    if (!mute_startup(d, stock, n) || !by_name(d, stock, n, PROSND_MYPAGE, PROSND_MYPAGE_N, &bars, why)) {
        free(d);
        if (!*why) *why = "user page sound archive not readable";
        return false;
    }
    *out = d;
    return true;
}

bool prosnd_netconnect(const uint8_t *stock, size_t n, const uint8_t *sys_bars, size_t bn, uint8_t **out, const char **why) {
    R bars = {sys_bars, bn, false};
    uint8_t *d = malloc(n);
    *why = NULL;
    if (!d) { *why = "out of memory"; return false; }
    memcpy(d, stock, n);
    if (!by_name(d, stock, n, PROSND_NETCONNECT, PROSND_NETCONNECT_N, &bars, why)) { free(d); return false; }
    *out = d;
    return true;
}

int prosnd_overlay_count(void) { return PROSND_OVERLAY_N; }
const char *prosnd_overlay_name(int i) { return i >= 0 && i < PROSND_OVERLAY_N ? PROSND_OVERLAY[i].file : NULL; }

// sounds.overlay_raw: the successor's sound at the stock file's loudness and length (quick
// settings clicks may grow until the successor sound's last audible sample + 5 ms)
bool prosnd_overlay(int i, const uint8_t *stock, size_t n, const uint8_t *ovl_bars, size_t bn,
                    uint8_t **out, size_t *on, const char **why) {
    R bars = {ovl_bars, bn, false};
    size_t wav;
    Pcm ref = {0}, nw;
    *why = "overlay sound not readable";
    if (i < 0 || i >= PROSND_OVERLAY_N || n % 2 || !n) return false;
    if (!bars_wav(&bars, PROSND_OVERLAY[i].ns2, &wav)) { *why = "a Switch 2 overlay sound is missing"; return false; }
    if (!bwav_pcm(&bars, wav, &nw)) return false;
    bool ok = false;
    double *v = NULL;
    size_t rn = n / 2, len = nw.len[0], N = rn;
    if (nw.rate != 48000 || nw.nch != 1) goto done;
    ref.nch = 1; ref.len[0] = rn;
    if (!(ref.ch[0] = malloc(rn * sizeof(int32_t)))) goto done;
    for (size_t k = 0; k < rn; k++) ref.ch[0][k] = (int16_t)(stock[2 * k] | stock[2 * k + 1] << 8);
    double g = match_gain(&ref, &nw, 0.0) * trim(PROSND_OVERLAY[i].ns2);
    if (PROSND_OVERLAY[i].grow) {
        size_t last = 0;
        bool any = false;
        for (size_t k = 0; k < len; k++) {
            double x = (double)nw.ch[0][k] * g;
            if (fabs(x) > PROSND_AUDIBLE) { last = k; any = true; }
        }
        if (any && last + 240 > N) N = len < last + 240 ? len : last + 240;
    }
    if (!(v = calloc(N ? N : 1, sizeof *v))) goto done;
    for (size_t k = 0; k < N && k < len; k++) v[k] = (double)nw.ch[0][k] * g;
    if (len > N) {
        if (N < PROSND_FADE) goto done;
        double step = (0.0 - 1.0) / (PROSND_FADE - 1);
        for (int k = 0; k < PROSND_FADE; k++) {
            double y = (double)k * step;
            y = y + 1.0;
            if (k == PROSND_FADE - 1) y = 0.0;
            v[N - PROSND_FADE + k] *= y;
        }
    }
    if (!(*out = malloc(N ? 2 * N : 2))) goto done;
    for (size_t k = 0; k < N; k++) w16(*out + 2 * k, (uint16_t)(int16_t)round_clip(v[k]));
    *on = 2 * N;
    ok = true;
    *why = NULL;
done:
    free(v);
    pcm_free(&ref); pcm_free(&nw);
    return ok;
}
