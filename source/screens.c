// Screens in the successor's System Settings style (dark theme): header with a rule, a left list
// whose selected row is lighter and carries the turning rainbow cursor, a vertical rule, details
// on the right, a footer rule fading at both ends with the button guide on the right. Dialogs dim
// the screen behind them. Everything is drawn in code: no Nintendo artwork.
#include <stdio.h>
#include <string.h>
#include "screens.h"
#include "ui.h"
#include "i18n.h"

// successor palettes, NS1 pixels = successor pixels / 1.5
typedef struct { Color bg, plate, dialog, line, fg, sub, accent, bg_accent, warn, bad; float dim; } Pal;
static const Pal DARK = {RGB(28, 28, 28), RGB(46, 46, 46), RGB(52, 52, 54), RGB(78, 78, 82), RGB(242, 242, 242),
                         RGB(164, 164, 170), RGB(32, 204, 255), RGB(47, 177, 228), RGB(255, 170, 40), RGB(255, 96, 82), 0.6f};
static const Pal LIGHT = {RGB(235, 235, 235), RGB(250, 250, 250), RGB(252, 252, 252), RGB(200, 200, 205), RGB(24, 24, 26),
                          RGB(100, 100, 108), RGB(2, 102, 216), RGB(21, 114, 254), RGB(196, 108, 0), RGB(210, 44, 30), 0.45f};
static const Pal *P = &DARK;
#define BG        (P->bg)                // Bg
#define PLATE     (P->plate)             // BgPlate: the selected row, cards
#define DIALOG    (P->dialog)
#define LINE      (P->line)
#define FG        (P->fg)                // FgMain
#define SUB       (P->sub)               // FgSub
#define ACCENT    (P->accent)            // FgAccent
#define BG_ACCENT (P->bg_accent)         // BgAccent
#define WARN      (P->warn)
#define BAD       (P->bad)

#define RING_T 4                         // cursor ring: 6 successor px
#define LOOP 400                         // frames per turn (the successor's ActiveLoop)

// layout
#define HEAD_Y 88
#define FOOT_Y 646
#define LIST_X 44
#define LIST_W 352
#define LIST_Y 118
#define ROW_H 64
#define ROW_GAP 8
#define RULE_X 428
#define PANE_X 474
#define PANE_R 1236
#define DLG_W 720
#define DLG_BTN_H 78

static const TextId MAIN_ITEMS[MAIN_COUNT] = {T_MAIN_INSTALL, T_MAIN_RESTORE, T_MAIN_REMOVE};
static const TextId MAIN_HELP[MAIN_COUNT] = {T_HELP_INSTALL, T_HELP_RESTORE, T_HELP_REMOVE};

static float phase(const View *v) { return (v->frame % LOOP) * 360.0f / LOOP; }

static void paragraph(int x, int y, int size, int lead, Color c, const char *s, bool center) {
    char line[200];
    while (*s) {
        const char *e = strchr(s, '\n');
        size_t n = e ? (size_t)(e - s) : strlen(s);
        snprintf(line, sizeof line, "%.*s", (int)n, s);
        if (center) ui_text_center(x, y, size, c, line); else ui_text(x, y, size, c, line);
        y += lead;
        s += n + (e != NULL);
    }
}

static void wrap_text(const char *s, int size, int maxw, char *out, size_t cap);
static void wrap_even(const char *s, int size, int maxw, char *out, size_t cap);
#define PANE_TEXT_W 540                  // right panes: wrap width of the help text
#define PPANE_TEXT_W 500

// Wrapped help text in a pane.
static void pane_text(int x, int y, Color c, const char *s, int maxw) {
    static char buf[2048];
    wrap_even(s, 22, maxw, buf, sizeof buf);
    paragraph(x, y, 22, 34, c, buf, false);
}

static int lines(const char *s) { int n = 1; for (; *s; s++) n += *s == '\n'; return n; }

// The selected thing: lighter plate plus the rainbow ring just outside it.
static void cursor(const View *v, int x, int y, int w, int h, int r) {
    int o = RING_T + 2;
    ui_rainbow(x - o, y - o, w + 2 * o, h + 2 * o, r + o, RING_T, phase(v));
}

// ---- frame: header, footer, guide ----
static void logo_s(int x, int y, int k, float phase_deg) {   // two stacked tiles at k times 34 px
    ui_rainbow(x + 11 * k, y, 23 * k, 23 * k, 7 * k, 3 * k, phase_deg);
    ui_rect(x - 3 * k, y + 8 * k, 29 * k, 29 * k, 9 * k, BG);   // gap between the tiles
    ui_rect(x, y + 11 * k, 23 * k, 23 * k, 7 * k, FG);
}
static void logo(int x, int y) { logo_s(x, y, 1, 0); }       // the successor's tile (ring) on the console's

static void header(const char *title) {
    logo(60, 32);
    ui_text(110, 61, 30, FG, title);
    ui_hline(30, HEAD_Y, UI_W - 60, 1, LINE, 0);
}

typedef struct { char b; const char *label; } Hint;

static void footer(const Hint *h, int n, const char *left) {
    ui_hline(30, FOOT_Y, UI_W - 60, 1, LINE, 160);
    if (left) ui_text(60, 690, 20, SUB, left);
    int x = UI_W - 60;
    for (int i = n - 1; i >= 0; i--) {
        x -= ui_text_width(22, h[i].label);
        ui_text(x, 690, 22, FG, h[i].label);
        x -= 8 + 26;
        ui_button_glyph(x, 690, 26, h[i].b, FG, BG);
        x -= 34;
    }
}

// ---- list screens ----
static int row_y(int i) { return LIST_Y + i * (ROW_H + ROW_GAP); }

static void row(const View *v, int i, bool sel, bool focus, const char *label, Color c) {
    int y = row_y(i);
    if (sel) {
        ui_rect(LIST_X, y, LIST_W, ROW_H, 10, PLATE);
        if (focus) cursor(v, LIST_X, y, LIST_W, ROW_H, 10);
    }
    ui_text(LIST_X + 30, y + 41, 24, sel ? ACCENT : c, label);
}

static void status_rows(const View *v, int y) {
    const char *STATE[] = {tr(T_ST_NOT_INSTALLED), tr(T_ST_INSTALLED), tr(T_ST_OTHER)};
    const char *labels[3] = {tr(T_ST_SYSTEM), tr(T_ST_2ON1), tr(T_ST_BACKUPS)};
    char fw[64], nb[16];
    snprintf(fw, sizeof fw, "%s%s", v->fw ? v->fw : "?", v->fw_ok ? "" : tr(T_ST_UNTESTED));
    snprintf(nb, sizeof nb, "%d", v->nbackups);
    const char *vals[3] = {fw, STATE[v->state], nb};
    Color cols[3] = {v->fw_ok ? SUB : WARN, v->state ? ACCENT : SUB, SUB};
    ui_rect(PANE_X, y, PANE_R - PANE_X, 3 * 58, 14, PLATE);
    for (int i = 0; i < 3; i++) {
        int ry = y + i * 58;
        if (i) ui_hline(PANE_X + 24, ry, PANE_R - PANE_X - 48, 1, LINE, 0);
        ui_text(PANE_X + 24, ry + 37, 22, FG, labels[i]);
        ui_text_right(PANE_R - 24, ry + 37, 22, cols[i], vals[i]);
    }
}

static void pretty_stamp(const char *s, char *out, size_t n) {   // 20261205-020207 -> 2026-12-05  02:02:07
    if (strlen(s) == 15) snprintf(out, n, "%.4s-%.2s-%.2s  %.2s:%.2s:%.2s", s, s + 4, s + 6, s + 9, s + 11, s + 13);
    else snprintf(out, n, "%s", s);
}

// ---- parts screen ----
#define PL_W 600                         // its list is wider: labels plus switches
#define PRULE_X 676
#define PPANE_X 716

#define PART_NAME(p) tr((TextId)(T_PN_BASE + (p)))
#define PART_HELP(p) tr((TextId)(T_PH_BASE + (p)))

#define PRO_ROWS 5
static const int PRO_ITEMS[PRO_ROWS] = {PART_ICONS, PART_HUD, PART_SND_HOME, PART_SND_USER, PART_SND_OVERLAY};
int screens_parts_count(const View *v) { return 12 + (v->pro ? (v->pro_ok ? PRO_ROWS : 1) : 0) + 1; }
int screens_parts_item(const View *v, int row) {
    if (row < 12) return PART_HOME + row;
    row -= 12;
    if (v->pro) {
        if (!v->pro_ok) { if (row == 0) return ITEM_NS2; row--; }
        else if (row < PRO_ROWS) return PRO_ITEMS[row];
        else row -= PRO_ROWS;
    }
    return ITEM_INSTALL;
}

static int parts_first(const View *v) { return v->psel > 6 ? v->psel - 6 : 0; }

// successor toggle switch: accent track with the knob right when on, grey track when off
static void toggle(int x, int y, bool on) {
    ui_rect(x, y, 52, 30, 15, on ? BG_ACCENT : LINE);
    ui_circle(x + (on ? 37 : 15), y + 15, 11, RGB(255, 255, 255));
}

static void ns2_value(const View *v, int f, char *val, size_t n) {
    Ns2State st = v->ns2 ? v->ns2->state[f] : NS2_ABSENT;
    if (st == NS2_OK) snprintf(val, n, "%s", tr(T_NS2_OK));
    else if (st == NS2_INCOMPLETE)   // item names can be non-ASCII: show the count only
        snprintf(val, n, tr(f == NS2_LAYOUT ? T_NS2_TEX_MISSING : T_NS2_SND_MISSING), v->ns2->missing[f]);
    else snprintf(val, n, "%s", v->ns2 ? tr_msg(v->ns2->detail[f]) : "?");
}

// The four successor files and what the check found (Pro files present but not usable).
static void ns2_table(const View *v, int x, int y, int r) {
    const char *LABEL[NS2_NFILES] = {tr(T_NS2_HUD_FONT), tr(T_NS2_LAYOUT), tr(T_NS2_SYS_SND), tr(T_NS2_OVL_SND)};
    ui_rect(x, y, r - x, NS2_NFILES * 58, 14, PLATE);
    for (int f = 0; f < NS2_NFILES; f++) {
        int ry = y + f * 58;
        if (f) ui_hline(x + 24, ry, r - x - 48, 1, LINE, 0);
        ui_text(x + 24, ry + 37, 22, FG, LABEL[f]);
        Ns2State st = v->ns2 ? v->ns2->state[f] : NS2_ABSENT;
        char val[120];
        ns2_value(v, f, val, sizeof val);
        ui_text_right(r - 24, ry + 37, 20, st == NS2_OK ? ACCENT : WARN, val);
    }
}

void screens_ns2_text(const View *v, char *out, size_t n) {
    const char *LABEL[NS2_NFILES] = {tr(T_NS2_HUD_FONT), tr(T_NS2_LAYOUT), tr(T_NS2_SYS_SND), tr(T_NS2_OVL_SND)};
    size_t o = (size_t)snprintf(out, n, "%s", tr(T_NS2_INTRO));
    for (int f = 0; f < NS2_NFILES && o < n; f++) {
        char val[120];
        ns2_value(v, f, val, sizeof val);
        o += (size_t)snprintf(out + o, n - o, tr(T_NS2_LINE), LABEL[f], val);
    }
    if (o < n) snprintf(out + o, n - o, "%s", tr(T_NS2_OUTRO));
}

static int chosen_layouts(const View *v) { int n = 0; for (int k = PART_HOME; k <= PART_OTHER; k++) n += !!(v->parts & PART_BIT(k)); return n; }

static void parts_screen(const View *v, bool focus) {
    header(tr(T_TITLE_PARTS));
    int n = screens_parts_count(v), first = parts_first(v);
    for (int i = first; i < n && i < first + 7; i++) {
        int item = screens_parts_item(v, i), y = row_y(i - first);
        bool sel = v->psel == i;
        if (sel) {
            ui_rect(LIST_X, y, PL_W, ROW_H, 10, PLATE);
            if (focus) cursor(v, LIST_X, y, PL_W, ROW_H, 10);
        }
        if (item == ITEM_INSTALL) { ui_text_center(LIST_X + PL_W / 2, y + 41, 24, ACCENT, tr(T_ROW_INSTALL)); continue; }
        if (item == ITEM_NS2) {                            // status: opens the check's details
            ui_text(LIST_X + 30, y + 41, 24, sel ? ACCENT : FG, tr(T_NS2_FILES));
            ui_text_right(LIST_X + PL_W - 30, y + 41, 22, WARN, tr(T_NS2_ATTENTION));
            continue;
        }
        ui_text(LIST_X + 30, y + 41, 24, sel ? ACCENT : FG, PART_NAME(item));
        int tx = LIST_X + PL_W - 30 - 52;
        if (item >= PART_SND_HOME) {                       // Pro tag
            int w = ui_text_width(16, "Pro") + 20;
            ui_rect(tx - 16 - w, y + 18, w, 28, 14, LINE);
            ui_text(tx - 16 - w + 10, y + 38, 16, FG, "Pro");
        }
        toggle(tx, y + 17, v->parts & PART_BIT(item));
    }
    if (n > 7) {                                           // scroll bar: more rows above / below
        int top = row_y(0), h = row_y(6) + ROW_H - top, th = h * 7 / n;
        ui_rect(LIST_X + PL_W + 12, top, 4, h, 2, LINE);
        ui_rect(LIST_X + PL_W + 12, top + (h - th) * first / (n - 7), 4, th, 2, SUB);
    }
    ui_vline(PRULE_X, HEAD_Y + 18, FOOT_Y - HEAD_Y - 36, 1, LINE);
    int item = screens_parts_item(v, v->psel);
    char t[512];
    if (item == ITEM_INSTALL) {
        int k = chosen_layouts(v), snd = !!(v->parts & PARTS_SOUND), ico = k && (v->parts & (PART_BIT(PART_ICONS) | PART_BIT(PART_HUD)));
        ui_text(PPANE_X, 152, 30, FG, tr(T_PANE_INSTALL));
        char what[128];
        const char *extra = ico && snd ? tr(T_PANE_WITH_LOOK_SOUNDS) : ico ? tr(T_PANE_WITH_LOOK) : snd ? tr(T_PANE_AND_SOUNDS) : "";
        if (k == 12) snprintf(what, sizeof what, "%s", tr(T_PANE_EVERY));
        else if (k) snprintf(what, sizeof what, tr(T_PANE_SOME), k);
        else { snprintf(what, sizeof what, "%s", tr(T_PANE_SOUNDS_ONLY)); extra = ""; }
        if (!k && !snd) snprintf(t, sizeof t, "%s", tr(T_PANE_NOTHING));
        else snprintf(t, sizeof t, tr(T_PANE_TEXT), what, extra);
        pane_text(PPANE_X, 200, SUB, t, PPANE_TEXT_W);
    } else if (item == ITEM_NS2) {
        ui_text(PPANE_X, 152, 30, FG, tr(T_NS2_FILES));
        pane_text(PPANE_X, 200, SUB, tr(T_NS2_IN_FOLDER), PPANE_TEXT_W);
        ns2_table(v, PPANE_X, 250, PANE_R);
    } else {
        ui_text(PPANE_X, 152, 30, FG, PART_NAME(item));
        pane_text(PPANE_X, 200, SUB, PART_HELP(item), PPANE_TEXT_W);
    }
    if (item == ITEM_INSTALL) { Hint h[] = {{'A', tr(T_HINT_INSTALL)}, {'B', tr(T_HINT_BACK)}}; footer(h, 2, NULL); }
    else { Hint h[] = {{'X', tr(T_HINT_INSTALL)}, {'A', tr(item == ITEM_NS2 ? T_HINT_DETAILS : T_HINT_CHOOSE)}, {'B', tr(T_HINT_BACK)}}; footer(h, 3, NULL); }
}

static void main_screen(const View *v, bool focus) {
    header(tr(T_APP));
    int item = v->sel;
    for (int i = 0; i < MAIN_COUNT; i++) row(v, i, v->sel == i, focus, tr(MAIN_ITEMS[i]), FG);
    ui_vline(RULE_X, HEAD_Y + 18, FOOT_Y - HEAD_Y - 36, 1, LINE);
    ui_text(PANE_X, 152, 30, FG, tr(MAIN_ITEMS[item]));
    pane_text(PANE_X, 200, SUB, tr(MAIN_HELP[item]), PANE_TEXT_W);
    status_rows(v, FOOT_Y - 24 - 3 * 58);
    char left[64];
    snprintf(left, sizeof left, "%s \xc2\xb7 v" APP_VERSION, tr(T_APP));
    Hint h[] = {{'-', tr(T_HINT_LANGUAGE)}, {'Y', tr(T_HINT_ABOUT)}, {'A', tr(T_HINT_OPEN)}, {'+', tr(T_HINT_EXIT)}};
    footer(h, 4, left);
}

static void backups_screen(const View *v, bool focus) {
    header(tr(T_TITLE_BACKUPS));
    int first = v->backup_sel > 6 ? v->backup_sel - 6 : 0;
    char s[40];
    for (int i = first; i < v->nbackups && i < first + 7; i++) {
        pretty_stamp(v->backups[i], s, sizeof s);
        row(v, i - first, v->backup_sel == i, focus, s, FG);
    }
    ui_vline(RULE_X, HEAD_Y + 18, FOOT_Y - HEAD_Y - 36, 1, LINE);
    if (!v->nbackups) {
        ui_text(PANE_X, 152, 30, FG, tr(T_BK_NONE));
        pane_text(PANE_X, 200, SUB, tr(T_BK_NONE_HELP), PANE_TEXT_W);
        Hint h[] = {{'B', tr(T_HINT_BACK)}};
        footer(h, 1, NULL);
        return;
    }
    pretty_stamp(v->backups[v->backup_sel], s, sizeof s);
    ui_text(PANE_X, 152, 30, FG, s);
    pane_text(PANE_X, 200, SUB, tr(T_BK_HELP), PANE_R - PANE_X);
    const char *bfw = v->backup_fw ? v->backup_fw[v->backup_sel] : "";
    bool same = bfw[0] && v->fw && !strcmp(bfw, v->fw);
    int y = 448;
    ui_rect(PANE_X, y, PANE_R - PANE_X, 58, 14, PLATE);
    ui_text(PANE_X + 24, y + 37, 22, FG, tr(T_BK_MADE_ON));
    ui_text_right(PANE_R - 24, y + 37, 22, same ? SUB : WARN, bfw[0] ? bfw : tr(T_BK_NOT_RECORDED));
    if (!same) {
        char note[160];
        if (bfw[0]) snprintf(note, sizeof note, tr(T_BK_NOW_RUNS), v->fw ? v->fw : "?");
        else snprintf(note, sizeof note, "%s", tr(T_BK_OLDER_APP));
        ui_text(PANE_X + 24, y + 96, 20, SUB, note);
    }
    Hint h[] = {{'X', tr(T_HINT_DELETE)}, {'A', tr(T_HINT_RESTORE)}, {'B', tr(T_HINT_BACK)}};
    footer(h, 3, NULL);
}

// ---- dialogs ----
#define DLG_TEXT_W (DLG_W - 80)

// The text with extra line breaks so no line is wider than maxw. Breaks go at spaces, and between
// CJK characters (kana, kanji, fullwidth forms) except before closing punctuation or after opening
// punctuation; a single piece wider than maxw stays on its own line.
static uint32_t utf8_next(const char **pp) {
    const unsigned char *p = (const unsigned char *)*pp;
    uint32_t cp = *p++;
    int n = cp >= 0xF0 ? 3 : cp >= 0xE0 ? 2 : cp >= 0xC0 ? 1 : 0;
    if (n) cp &= 0x3F >> n;
    while (n-- && (*p & 0xC0) == 0x80) cp = cp << 6 | (*p++ & 0x3F);
    *pp = (const char *)p;
    return cp;
}
static bool is_cjk(uint32_t cp) { return cp >= 0x2E80 && !(cp >= 0xE000 && cp <= 0xF8FF); }   // not the button glyphs
static bool no_line_start(uint32_t cp) {
    static const uint32_t L[] = {0x3001, 0x3002, 0xFF0C, 0xFF0E, 0xFF1A, 0xFF1B, 0xFF01, 0xFF1F, 0xFF09, 0x300D, 0x300F,
                                 0x300B, 0x3009, 0x3011, 0x30FC, 0x2026, 0x30FB, 0xFF5E, 0x3041, 0x3043, 0x3045, 0x3047,
                                 0x3049, 0x3063, 0x3083, 0x3085, 0x3087, 0x30A1, 0x30A3, 0x30A5, 0x30A7, 0x30A9, 0x30C3,
                                 0x30E3, 0x30E5, 0x30E7, '.', ',', ':', ';', '!', '?', ')', ']', '%', '/'};
    for (size_t i = 0; i < sizeof L / sizeof *L; i++) if (L[i] == cp) return true;
    return false;
}
static bool no_line_end(uint32_t cp) {
    return cp == 0xFF08 || cp == 0x300C || cp == 0x300E || cp == 0x300A || cp == 0x3008 || cp == 0x3010 || cp == '(';
}

// Names that stay on one line: no break at the space inside "2on1 UI" or "Switch 2".
static bool glued(const char *start, const char *at) {
    const char *t = at;
    while (t > start && t[-1] == ' ') t--;
    static const char *const W[] = {"2on1", "Switch"};
    for (int i = 0; i < 2; i++) {
        size_t n = strlen(W[i]);
        if ((size_t)(t - start) >= n && !memcmp(t - n, W[i], n) && (t - n == start || t[-n - 1] == ' ' || (unsigned char)t[-n - 1] >= 0x80))
            return (!strncmp(at, "UI", 2) && i == 0) || (at[0] == '2' && i == 1);
    }
    return false;
}

static void wrap_text(const char *s, int size, int maxw, char *out, size_t cap) {
    size_t o = 0;
    while (*s && o + 1 < cap) {
        const char *e = strchr(s, '\n'), *end = e ? e : s + strlen(s);
        const char *start = s, *brk = NULL, *brk_next = NULL, *p = s;
        int w = 0, w_at_brk = 0;
        uint32_t prev = 0;
        while (p < end) {
            const char *at = p;
            uint32_t cp = utf8_next(&p);
            // a break before cp?
            if (at > start && cp != ' ' && ((prev == ' ' && !glued(start, at)) ||
                ((is_cjk(cp) || is_cjk(prev)) && !no_line_start(cp) && !no_line_end(prev) && prev != ' '))) {
                brk = at; w_at_brk = w;
                const char *t = at;                              // the line ends before the spaces
                while (t > start && t[-1] == ' ') t--;
                brk_next = at; brk = t;
            }
            char one[5] = {0};
            memcpy(one, at, (size_t)(p - at));
            w += ui_text_width(size, one);
            if (w > maxw && brk && brk > start) {               // wrap at the last break
                o += (size_t)snprintf(out + o, cap - o, "%.*s\n", (int)(brk - start), start);
                if (o >= cap) break;
                start = brk_next; w -= w_at_brk; brk = NULL;
            }
            prev = cp;
        }
        if (o < cap) o += (size_t)snprintf(out + o, cap - o, "%.*s%s", (int)(end - start), start, e ? "\n" : "");
        if (o >= cap) { o = cap - 1; break; }
        s = e ? e + 1 : end;
    }
    out[o < cap ? o : cap - 1] = 0;
}
// wrap each paragraph at the narrowest width that keeps its line count, so lines come out even
// (no single word left alone on the last line)
static void wrap_even(const char *s, int size, int maxw, char *out, size_t cap) {
    size_t o = 0;
    char para[1024], tmp[2048];
    while (*s && o + 1 < cap) {
        const char *e = strchr(s, '\n');
        size_t n = e ? (size_t)(e - s) : strlen(s);
        if (n >= sizeof para) n = sizeof para - 1;
        memcpy(para, s, n); para[n] = 0;
        wrap_text(para, size, maxw, tmp, sizeof tmp);
        int want = lines(tmp), lo = maxw / 3, hi = maxw;
        while (want > 1 && lo < hi) {                    // smallest width with the same line count
            int mid = (lo + hi) / 2;
            wrap_text(para, size, mid, tmp, sizeof tmp);
            if (lines(tmp) == want) hi = mid; else lo = mid + 1;
        }
        wrap_text(para, size, hi, tmp, sizeof tmp);
        o += (size_t)snprintf(out + o, cap - o, "%s%s", tmp, e ? "\n" : "");
        if (o >= cap) { o = cap - 1; break; }
        s += (e ? (size_t)(e - s) : strlen(s)) + (e != NULL);
    }
    out[o < cap ? o : cap - 1] = 0;
}
static const char *dlg_text(const View *v) {
    static char buf[2048];
    wrap_even(v->message ? v->message : "", 24, DLG_TEXT_W, buf, sizeof buf);
    return buf;
}
static int dlg_h(const View *v) { return 64 + lines(dlg_text(v)) * 36 + 40 + DLG_BTN_H; }
static int dlg_y(const View *v) { return (UI_H - dlg_h(v)) / 2; }
static bool two_buttons(Screen s) { return (s >= S_CONFIRM_INSTALL && s <= S_CONFIRM_DELETE) || s == S_DISCLAIMER; }

static void dialog(const View *v) {
    int x = (UI_W - DLG_W) / 2, y = dlg_y(v), h = dlg_h(v);
    ui_rect(x, y, DLG_W, h, 21, DIALOG);
    paragraph(UI_W / 2, y + 64 + 10, 24, 36, v->screen == S_ERROR ? BAD : FG, dlg_text(v), true);
    int by = y + h - DLG_BTN_H;
    ui_hline(x, by, DLG_W, 1, LINE, 0);
    if (two_buttons(v->screen)) {
        const char *ok[] = {tr(T_BTN_INSTALL), tr(T_BTN_REMOVE), tr(T_BTN_RESTORE), tr(T_BTN_DELETE)};
        ui_vline(UI_W / 2, by, DLG_BTN_H, 1, LINE);
        const char *labels[2] = {tr(T_BTN_CANCEL), v->screen == S_DISCLAIMER ? tr(T_BTN_AGREE) : ok[v->screen - S_CONFIRM_INSTALL]};
        if (v->screen == S_DISCLAIMER) labels[0] = tr(T_BTN_QUIT);
        for (int i = 0; i < 2; i++) {
            int bx = x + i * DLG_W / 2;
            if (v->dsel == i) {
                ui_rect(bx + 16, by + 14, DLG_W / 2 - 32, DLG_BTN_H - 28, 10, PLATE);
                cursor(v, bx + 16, by + 14, DLG_W / 2 - 32, DLG_BTN_H - 28, 10);
            }
            ui_text_center(bx + DLG_W / 4, by + 48, 26, i ? ACCENT : FG, labels[i]);
        }
    } else {
        ui_rect(x + 16, by + 14, DLG_W - 32, DLG_BTN_H - 28, 10, PLATE);
        cursor(v, x + 16, by + 14, DLG_W - 32, DLG_BTN_H - 28, 10);
        ui_text_center(UI_W / 2, by + 48, 26, ACCENT, tr(v->screen == S_RESTART ? T_BTN_RESTART : v->fatal && v->screen == S_ERROR ? T_BTN_CLOSE : T_BTN_OK));
    }
}

// ---- language picker: a dialog with one row per choice ----
#define LANG_ROW_H 64
static int lang_h(void) { return 76 + LANG_ROWS * (LANG_ROW_H + 8) + 16; }
static int lang_row_y(int i) { return (UI_H - lang_h()) / 2 + 76 + i * (LANG_ROW_H + 8); }

static void lang_dialog(const View *v) {
    int x = (UI_W - DLG_W) / 2, y = (UI_H - lang_h()) / 2;
    ui_rect(x, y, DLG_W, lang_h(), 21, DIALOG);
    ui_text_center(UI_W / 2, y + 50, 26, FG, tr(T_LANG_TITLE));
    for (int i = 0; i < LANG_ROWS; i++) {
        int ry = lang_row_y(i), rx = x + 24, rw = DLG_W - 48;
        bool sel = v->lsel == i, cur = v->lang_choice == i;
        if (sel) { ui_rect(rx, ry, rw, LANG_ROW_H, 10, PLATE); cursor(v, rx, ry, rw, LANG_ROW_H, 10); }
        char label[96];
        if (i == 0) snprintf(label, sizeof label, tr(T_LANG_AUTO), i18n_name((Lang)v->lang_system));
        else snprintf(label, sizeof label, "%s", i18n_name((Lang)(i - 1)));
        ui_text(rx + 30, ry + 41, 24, sel ? ACCENT : FG, label);
        if (cur) ui_circle(rx + rw - 34, ry + LANG_ROW_H / 2, 6, ACCENT);      // the current choice
    }
}

// ---- progress ----
// Start-up: the mark, the name and the version in the middle, the current step below.
static void splash_screen(const View *v) {
    int k = 4, w = 34 * k;
    logo_s((UI_W - w) / 2, 196, k, phase(v));
    ui_text_center(UI_W / 2, 430, 40, FG, "2on1 UI");
    ui_text_center(UI_W / 2, 470, 22, SUB, "v" APP_VERSION);
    if (v->pwhat) ui_text_center(UI_W / 2, 600, 20, SUB, v->pwhat);
}

static void progress_screen(const View *v) {
    if (v->splash) { splash_screen(v); return; }
    header(tr(T_APP));
    int w = 640, x = (UI_W - w) / 2, y = 344;
    ui_text_center(UI_W / 2, 300, 28, FG, v->ptitle ? v->ptitle : "");
    // successor meter: rounded frame (border 3 successor px), accent track inside
    ui_frame(x, y, w, 20, 10, 2, FG);
    if (v->ptotal > 0 && v->pdone > 0) {
        int fw = (w - 8) * v->pdone / v->ptotal;
        if (fw < 12) fw = 12;
        ui_rect(x + 4, y + 4, fw, 12, 6, BG_ACCENT);
    }
    char pct[16] = "";
    if (v->ptotal > 0) snprintf(pct, sizeof pct, "%d%%", 100 * v->pdone / v->ptotal);
    ui_text_right(x + w, 396, 22, SUB, pct);
    ui_text(x, 396, 22, SUB, v->pwhat ? v->pwhat : "");
    footer(NULL, 0, tr(T_PR_WAIT));
}

Screen screens_under(Screen s) {
    return s == S_CONFIRM_RESTORE || s == S_CONFIRM_DELETE ? S_BACKUPS : s == S_CONFIRM_INSTALL || s == S_INFO ? S_PARTS :
           s == S_RESTART || s == S_ERROR || s == S_DISCLAIMER ? S_PROGRESS : S_MAIN;
}

void screens_draw(const View *v) {
    P = v->light ? &LIGHT : &DARK;
    ui_text_background(BG);
    ui_clear(BG);
    switch (v->screen) {
    case S_MAIN: main_screen(v, true); break;
    case S_BACKUPS: backups_screen(v, true); break;
    case S_PARTS: parts_screen(v, true); break;
    case S_PROGRESS: progress_screen(v); break;
    default: {                                                // dialogs
        Screen u = screens_under(v->screen);
        if (u == S_MAIN) main_screen(v, false);
        else if (u == S_BACKUPS) backups_screen(v, false);
        else if (u == S_PARTS) parts_screen(v, false);
        else if (v->splash) splash_screen(v);
        else header(tr(T_APP));
        ui_dim(P->dim);
        if (v->screen == S_LANG) lang_dialog(v); else dialog(v);
    }
    }
}

int screens_hit(const View *v, int x, int y) {
    if (v->screen == S_MAIN || v->screen == S_BACKUPS || v->screen == S_PARTS) {
        int first = v->screen == S_BACKUPS && v->backup_sel > 6 ? v->backup_sel - 6 : v->screen == S_PARTS ? parts_first(v) : 0;
        int total = v->screen == S_MAIN ? MAIN_COUNT : v->screen == S_BACKUPS ? v->nbackups : screens_parts_count(v);
        int w = v->screen == S_PARTS ? PL_W : LIST_W;
        for (int i = 0; i < 7 && first + i < total; i++)
            if (x >= LIST_X && x < LIST_X + w && y >= row_y(i) && y < row_y(i) + ROW_H) return first + i;
        return -1;
    }
    if (v->screen == S_PROGRESS) return -1;
    if (v->screen == S_LANG) {
        int x0 = (UI_W - DLG_W) / 2 + 24;
        for (int i = 0; i < LANG_ROWS; i++)
            if (x >= x0 && x < x0 + DLG_W - 48 && y >= lang_row_y(i) && y < lang_row_y(i) + LANG_ROW_H) return i;
        return -1;
    }
    int dx = (UI_W - DLG_W) / 2, by = dlg_y(v) + dlg_h(v) - DLG_BTN_H;
    if (x < dx || x >= dx + DLG_W || y < by || y >= by + DLG_BTN_H) return -1;
    return two_buttons(v->screen) ? (x >= UI_W / 2) : 0;
}
