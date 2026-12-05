// Screens in the successor's System Settings style (dark theme): header with a rule, a left list
// whose selected row is lighter and carries the turning rainbow cursor, a vertical rule, details
// on the right, a footer rule fading at both ends with the button guide on the right. Dialogs dim
// the screen behind them. Everything is drawn in code: no Nintendo artwork.
#include <stdio.h>
#include <string.h>
#include "screens.h"
#include "ui.h"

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

static const char *MAIN_ITEMS[MAIN_COUNT] = {"Install 2on1 UI", "Restore a backup", "Remove 2on1"};
static const char *MAIN_HELP[MAIN_COUNT] = {
    "Builds 2on1 UI from this console's own\nsystem files and installs it. Choose the\nscreens you want; the rest stay stock.\n\nNo system file is changed: Atmosph\xc3\xa8re loads\nthe new files from the SD card at boot. The\nfiles installed now are backed up first.",
    "Puts back the files saved before an install\nor a removal.\n\nBackups live in sdmc:/2on1/backups.\nYou can delete old ones there with \xee\x83\xa2.",
    "Removes every 2on1 file so HOME looks\nstock again.\n\nThe files are backed up first."};
const char *const SCREENS_ABOUT = "2on1 UI lives on the SD card: Atmosph\xc3\xa8re loads it at boot, and no system file is changed. Remove it and the console is stock again.\n\n"
    "An independent project, not related to NXThemes Installer or other theme tools. They change the same files, so do not mix them: remove one before using another.\n\n"
    "Light and dark themes are fully supported.\nMIT licence \xc2\xb7 github.com/natsumecy/2on1-ui";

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

static int lines(const char *s) { int n = 1; for (; *s; s++) n += *s == '\n'; return n; }

// The selected thing: lighter plate plus the rainbow ring just outside it.
static void cursor(const View *v, int x, int y, int w, int h, int r) {
    int o = RING_T + 2;
    ui_rainbow(x - o, y - o, w + 2 * o, h + 2 * o, r + o, RING_T, phase(v));
}

// ---- frame: header, footer, guide ----
static void logo(int x, int y) {          // two stacked tiles: the successor's (ring) on the console's
    ui_rainbow(x + 11, y, 23, 23, 7, 3, 0);
    ui_rect(x - 3, y + 8, 29, 29, 9, BG);   // gap between the tiles
    ui_rect(x, y + 11, 23, 23, 7, FG);
}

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
    static const char *STATE[] = {"Not installed", "Installed", "Another version"};
    const char *labels[3] = {"System version", "2on1 UI", "Backups"};
    char fw[48], nb[16];
    snprintf(fw, sizeof fw, "%s%s", v->fw ? v->fw : "?", v->fw_ok ? "" : "  (untested)");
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

static const char *PART_NAME[PART_COUNT] = {
    "System palette", "HOME Menu", "Lock screen", "System Settings", "User page", "Quick settings",
    "Notifications", "Power menu and overlays", "Controllers", "Album", "Keyboard",
    "User select and PIN", "Other system screens", "HOME sounds", "User page sounds", "Overlay sounds",
    "Icons and animations", "Clock and battery digits"};
static const char *PART_HELP[PART_COUNT] = {
    "",
    "The HOME Menu: software, the navigation\nbuttons, All Software, news, the options\nmenu, virtual game cards and HOME's other\nsmall screens (gifts, data transfer, ...).",
    "The lock screen: clock, battery and news.",
    "System Settings.",
    "Your user page: friends, profile and the\nuser settings.",
    "The quick settings menu (hold HOME).",
    "The notification pop-ups.",
    "The power menu (hold POWER) and the\noverlay's other screens.",
    "The controller screens (grip and order,\nfind controllers, ...).",
    "The Album and the screenshot editor.",
    "The on-screen keyboards.",
    "Choosing a user, and the parental controls\nPIN entry.",
    "amiibo settings, data management, error\nscreens, network connection, first-time\nsetup and Mii Maker.",
    "HOME's sounds, made from your own\nSwitch 2 files and matched to the\nloudness of the console's sounds.",
    "The user page's sounds, made from your\nown Switch 2 files.",
    "Notification and quick settings sounds,\nmade from your own Switch 2 files.",
    "The Switch 2's navigation icons with their\npress animations, the online service mark,\ngame card and screen header icons, drawn\nfrom your own Switch 2 files.\n\nThey go on the screens chosen above.",
    "The clock and battery digits of HOME, the\nlock screen, quick settings and the\ncontroller screens in the Switch 2's HUD\nfont, drawn from your own Switch 2 files.\n\nThey go on the screens chosen above."};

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

// The four successor files and what the check found (Pro files present but not usable).
static void ns2_table(const View *v, int x, int y, int r) {
    static const char *LABEL[NS2_NFILES] = {"HUD font", "HOME layout", "System sounds", "Overlay sounds"};
    ui_rect(x, y, r - x, NS2_NFILES * 58, 14, PLATE);
    for (int f = 0; f < NS2_NFILES; f++) {
        int ry = y + f * 58;
        if (f) ui_hline(x + 24, ry, r - x - 48, 1, LINE, 0);
        ui_text(x + 24, ry + 37, 22, FG, LABEL[f]);
        Ns2State st = v->ns2 ? v->ns2->state[f] : NS2_ABSENT;
        char val[120];
        if (st == NS2_OK) snprintf(val, sizeof val, "OK");
        else if (st == NS2_INCOMPLETE)   // item names can be non-ASCII: show the count only
            snprintf(val, sizeof val, "%d %s missing", v->ns2->missing[f], f == NS2_LAYOUT ? "textures" : "sounds");
        else snprintf(val, sizeof val, "%s", v->ns2 ? v->ns2->detail[f] : "?");
        ui_text_right(r - 24, ry + 37, 20, st == NS2_OK ? ACCENT : WARN, val);
    }
}

void screens_ns2_text(const View *v, char *out, size_t n) {
    static const char *LABEL[NS2_NFILES] = {"HUD font", "HOME layout", "System sounds", "Overlay sounds"};
    size_t o = (size_t)snprintf(out, n, "The Switch 2 parts appear once all four files from your own Switch 2 are in sdmc:/2on1/ns2 and pass the check.\n");
    for (int f = 0; f < NS2_NFILES && o < n; f++) {
        Ns2State st = v->ns2 ? v->ns2->state[f] : NS2_ABSENT;
        if (st == NS2_OK) o += (size_t)snprintf(out + o, n - o, "\n%s: OK", LABEL[f]);
        else if (st == NS2_INCOMPLETE)
            o += (size_t)snprintf(out + o, n - o, "\n%s: %d %s missing", LABEL[f], v->ns2->missing[f], f == NS2_LAYOUT ? "textures" : "sounds");
        else o += (size_t)snprintf(out + o, n - o, "\n%s: %s", LABEL[f], v->ns2 ? v->ns2->detail[f] : "?");
    }
    if (o < n) snprintf(out + o, n - o, "\n\nFix the files marked above, then open this app again.");
}

static int chosen_layouts(const View *v) { int n = 0; for (int k = PART_HOME; k <= PART_OTHER; k++) n += !!(v->parts & PART_BIT(k)); return n; }

static void parts_screen(const View *v, bool focus) {
    header("Choose What to Install");
    int n = screens_parts_count(v), first = parts_first(v);
    for (int i = first; i < n && i < first + 7; i++) {
        int item = screens_parts_item(v, i), y = row_y(i - first);
        bool sel = v->psel == i;
        if (sel) {
            ui_rect(LIST_X, y, PL_W, ROW_H, 10, PLATE);
            if (focus) cursor(v, LIST_X, y, PL_W, ROW_H, 10);
        }
        if (item == ITEM_INSTALL) { ui_text_center(LIST_X + PL_W / 2, y + 41, 24, ACCENT, "Install"); continue; }
        if (item == ITEM_NS2) {                            // status: opens the check's details
            ui_text(LIST_X + 30, y + 41, 24, sel ? ACCENT : FG, "Switch 2 files");
            ui_text_right(LIST_X + PL_W - 30, y + 41, 22, WARN, "Needs attention");
            continue;
        }
        ui_text(LIST_X + 30, y + 41, 24, sel ? ACCENT : FG, PART_NAME[item]);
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
    char t[200];
    if (item == ITEM_INSTALL) {
        int k = chosen_layouts(v), snd = !!(v->parts & PARTS_SOUND), ico = k && (v->parts & (PART_BIT(PART_ICONS) | PART_BIT(PART_HUD)));
        ui_text(PPANE_X, 152, 30, FG, "Install");
        char what[96];
        const char *extra = ico && snd ? ",\nthe Switch 2 look and the sounds" : ico ? "\nwith the Switch 2 look" : snd ? " and the sounds" : "";
        if (k == 12) snprintf(what, sizeof what, "Every screen%s", extra);
        else if (k) snprintf(what, sizeof what, "%d of 12 screens%s", k, extra);
        else snprintf(what, sizeof what, "Sounds only");
        if (!k && !snd) snprintf(t, sizeof t, "Nothing is chosen yet.");
        else snprintf(t, sizeof t, "%s.\n\nScreens not chosen stay (or go back to)\nstock. The files installed now are backed\nup first.", what);
        paragraph(PPANE_X, 200, 22, 34, SUB, t, false);
    } else if (item == ITEM_NS2) {
        ui_text(PPANE_X, 152, 30, FG, "Switch 2 files");
        paragraph(PPANE_X, 200, 22, 34, SUB, "Files in sdmc:/2on1/ns2:", false);
        ns2_table(v, PPANE_X, 250, PANE_R);
    } else {
        ui_text(PPANE_X, 152, 30, FG, PART_NAME[item]);
        paragraph(PPANE_X, 200, 22, 34, SUB, PART_HELP[item], false);
    }
    if (item == ITEM_INSTALL) { Hint h[] = {{'A', "Install"}, {'B', "Back"}}; footer(h, 2, NULL); }
    else { Hint h[] = {{'X', "Install"}, {'A', item == ITEM_NS2 ? "Details" : "Choose"}, {'B', "Back"}}; footer(h, 3, NULL); }
}

static void main_screen(const View *v, bool focus) {
    header("2on1 UI Installer");
    int item = v->sel;
    for (int i = 0; i < MAIN_COUNT; i++) row(v, i, v->sel == i, focus, MAIN_ITEMS[i], FG);
    ui_vline(RULE_X, HEAD_Y + 18, FOOT_Y - HEAD_Y - 36, 1, LINE);
    ui_text(PANE_X, 152, 30, FG, MAIN_ITEMS[item]);
    paragraph(PANE_X, 200, 22, 34, SUB, MAIN_HELP[item], false);
    status_rows(v, FOOT_Y - 24 - 3 * 58);
    Hint h[] = {{'Y', "About"}, {'A', "Open"}, {'+', "Exit"}};
    footer(h, 3, "2on1 UI Installer \xc2\xb7 v0.1.0");
}

static void backups_screen(const View *v, bool focus) {
    header("Restore a Backup");
    int first = v->backup_sel > 6 ? v->backup_sel - 6 : 0;
    char s[40];
    for (int i = first; i < v->nbackups && i < first + 7; i++) {
        pretty_stamp(v->backups[i], s, sizeof s);
        row(v, i - first, v->backup_sel == i, focus, s, FG);
    }
    ui_vline(RULE_X, HEAD_Y + 18, FOOT_Y - HEAD_Y - 36, 1, LINE);
    if (!v->nbackups) {
        ui_text(PANE_X, 152, 30, FG, "No backups");
        paragraph(PANE_X, 200, 22, 34, SUB, "An install or a removal makes one.", false);
        Hint h[] = {{'B', "Back"}};
        footer(h, 1, NULL);
        return;
    }
    pretty_stamp(v->backups[v->backup_sel], s, sizeof s);
    ui_text(PANE_X, 152, 30, FG, s);
    paragraph(PANE_X, 200, 22, 34, SUB,
              "The 2on1 files that were on the SD card just\nbefore this time.\n\n\xee\x83\xa0  Restore: put them back (the console restarts).\n\xee\x83\xa2  Delete: remove this backup from the SD card.", false);
    const char *bfw = v->backup_fw ? v->backup_fw[v->backup_sel] : "";
    bool same = bfw[0] && v->fw && !strcmp(bfw, v->fw);
    int y = 448;
    ui_rect(PANE_X, y, PANE_R - PANE_X, 58, 14, PLATE);
    ui_text(PANE_X + 24, y + 37, 22, FG, "Made on system version");
    ui_text_right(PANE_R - 24, y + 37, 22, same ? SUB : WARN, bfw[0] ? bfw : "Not recorded");
    if (!same) {
        char note[96];
        if (bfw[0]) snprintf(note, sizeof note, "This console now runs %s.", v->fw ? v->fw : "?");
        else snprintf(note, sizeof note, "Made by an older installer version.");
        ui_text(PANE_X + 24, y + 96, 20, SUB, note);
    }
    Hint h[] = {{'X', "Delete"}, {'A', "Restore"}, {'B', "Back"}};
    footer(h, 3, NULL);
}

// ---- dialogs ----
#define DLG_TEXT_W (DLG_W - 80)

// The text with extra line breaks so no line is wider than maxw (breaks between words; a single
// word wider than maxw stays on its own line).
static void wrap_text(const char *s, int size, int maxw, char *out, size_t cap) {
    size_t o = 0;
    char line[400];
    while (*s && o + 2 < cap) {
        const char *e = strchr(s, '\n');
        size_t n = e ? (size_t)(e - s) : strlen(s), ln = 0;
        for (size_t i = 0; i < n;) {
            size_t j = i;                                    // next word: s[i..j), with its leading spaces
            while (j < n && s[j] == ' ') j++;
            while (j < n && s[j] != ' ') j++;
            size_t keep = ln;
            if (ln + (j - i) < sizeof line - 1) { memcpy(line + ln, s + i, j - i); ln += j - i; line[ln] = 0; }
            if (keep && ui_text_width(size, line) > maxw) {  // break before this word
                line[keep] = 0;
                o += (size_t)snprintf(out + o, cap - o, "%s\n", line);
                size_t k = i;
                while (k < j && s[k] == ' ') k++;
                ln = j - k;
                memcpy(line, s + k, ln); line[ln] = 0;
            }
            i = j;
            if (o + 2 >= cap) break;
        }
        line[ln] = 0;
        o += (size_t)snprintf(out + o, cap - o, "%s%s", line, e ? "\n" : "");
        if (o >= cap) { o = cap - 1; break; }
        s += n + (e != NULL);
    }
    out[o < cap ? o : cap - 1] = 0;
}
// wrap each paragraph at the narrowest width that keeps its line count, so lines come out even
// (no single word left alone on the last line)
static void wrap_even(const char *s, int size, int maxw, char *out, size_t cap) {
    size_t o = 0;
    char para[512], tmp[1024];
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
    static char buf[1024];
    wrap_even(v->message ? v->message : "", 24, DLG_TEXT_W, buf, sizeof buf);
    return buf;
}
static int dlg_h(const View *v) { return 64 + lines(dlg_text(v)) * 36 + 40 + DLG_BTN_H; }
static int dlg_y(const View *v) { return (UI_H - dlg_h(v)) / 2; }
static bool two_buttons(Screen s) { return s >= S_CONFIRM_INSTALL && s <= S_CONFIRM_DELETE; }

static void dialog(const View *v) {
    int x = (UI_W - DLG_W) / 2, y = dlg_y(v), h = dlg_h(v);
    ui_rect(x, y, DLG_W, h, 21, DIALOG);
    paragraph(UI_W / 2, y + 64 + 10, 24, 36, v->screen == S_ERROR ? BAD : FG, dlg_text(v), true);
    int by = y + h - DLG_BTN_H;
    ui_hline(x, by, DLG_W, 1, LINE, 0);
    if (two_buttons(v->screen)) {
        static const char *ok[] = {"Install", "Remove", "Restore", "Delete"};
        ui_vline(UI_W / 2, by, DLG_BTN_H, 1, LINE);
        const char *labels[2] = {"Cancel", ok[v->screen - S_CONFIRM_INSTALL]};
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
        ui_text_center(UI_W / 2, by + 48, 26, ACCENT, v->screen == S_RESTART ? "Restart" : v->fatal && v->screen == S_ERROR ? "Close" : "OK");
    }
}

// ---- progress ----
static void progress_screen(const View *v) {
    header("2on1 UI Installer");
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
    footer(NULL, 0, "Please wait. Do not turn the console off.");
}

Screen screens_under(Screen s) {
    return s == S_CONFIRM_RESTORE || s == S_CONFIRM_DELETE ? S_BACKUPS : s == S_CONFIRM_INSTALL || s == S_INFO ? S_PARTS :
           s == S_RESTART || s == S_ERROR ? S_PROGRESS : S_MAIN;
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
        else header("2on1 UI Installer");
        ui_dim(P->dim);
        dialog(v);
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
    int dx = (UI_W - DLG_W) / 2, by = dlg_y(v) + dlg_h(v) - DLG_BTN_H;
    if (x < dx || x >= dx + DLG_W || y < by || y >= by + DLG_BTN_H) return -1;
    return two_buttons(v->screen) ? (x >= UI_W / 2) : 0;
}
