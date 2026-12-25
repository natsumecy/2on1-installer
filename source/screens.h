// What the installer shows, drawn in the successor's System Settings style. Pure drawing from a
// View (no libnx), so tests/host_ui.c can render every screen to PNG on a PC.
#pragma once
#ifndef APP_VERSION                      // set by the Makefile (APP_VERSION, also the hbmenu version)
#error "APP_VERSION not defined"
#endif
#include <stdbool.h>
#include <stddef.h>
#include "core/ns2.h"
#include "core/parts.h"

typedef enum {
    S_MAIN, S_BACKUPS, S_PARTS,                              // list screens
    S_CONFIRM_INSTALL, S_CONFIRM_REMOVE, S_CONFIRM_RESTORE, S_CONFIRM_DELETE,   // two-button dialogs
    S_PROGRESS, S_RESTART, S_ERROR, S_INFO, S_ABOUT, S_LANG, S_DISCLAIMER          // one-button dialogs (S_INFO: a note on the parts screen)
} Screen;

// Every row opens the next step (a screen or a confirmation); About is Y, Exit is +.
enum { MAIN_INSTALL, MAIN_RESTORE, MAIN_REMOVE, MAIN_COUNT };
// rows of the parts screen besides the parts themselves
enum { ITEM_NS2 = 100, ITEM_INSTALL = 101 };
enum { STATE_SHOWN_NONE, STATE_SHOWN_BASIC, STATE_SHOWN_OTHER };

typedef struct {
    Screen screen;
    int sel;                         // main menu item
    int backup_sel, nbackups;
    const char (*backups)[32];       // "YYYYMMDD-HHMMSS", newest first
    const char (*backup_fw)[16];     // system version each backup was made on ("" = not recorded)
    int dsel;                        // dialog button: 0 = cancel (left), 1 = confirm (right)
    const char *fw;                  // "23.5.0"
    bool fw_ok;
    int state;                       // STATE_SHOWN_*
    const char *message;             // dialog / error text ('\n' separated)
    bool fatal;                      // error dialog closes the app
    const char *ptitle, *pwhat;      // progress
    int pdone, ptotal;
    uint32_t parts;                  // parts screen: chosen parts (PART_BIT)
    int psel;                        // parts screen row (screens_parts_item maps it)
    bool pro;                        // sdmc:/switch/2on1/ns2 exists: Pro rows are shown (only then)
    bool pro_ok;                     // and every file passed the check (else one status row)
    const Ns2Report *ns2;
    bool light;                      // the console's light theme
    unsigned frame;                  // animation clock (60 per second)
    int lang_choice;                 // 0 = same as the console, else Lang + 1
    int lang_system;                 // Lang of the console's system language
    int lsel;                        // language picker row (0 = same as the console)
    bool splash;                     // start-up: the progress screen is the splash (logo, name, version)
} View;

void screens_draw(const View *v);
// The check of sdmc:/switch/2on1/ns2 as dialog text (one line per file).
void screens_ns2_text(const View *v, char *out, size_t n);
// Touch: index of the list item or dialog button under (x, y), or -1.
int screens_hit(const View *v, int x, int y);
// Parts screen rows: the layout parts, the Pro parts (or a status row) when v->pro, Install.
int screens_parts_count(const View *v);
int screens_parts_item(const View *v, int row);   // PART_* or ITEM_*
// Screen a dialog sits on.
Screen screens_under(Screen s);
#define LANG_ROWS 6                      // language picker: same as the console, English, 简体中文, 日本語, Deutsch, Français
