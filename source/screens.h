// What the installer shows, drawn in the successor's System Settings style. Pure drawing from a
// View (no libnx), so tests/host_ui.c can render every screen to PNG on a PC.
#pragma once
#include <stdbool.h>
#include "core/ns2.h"
#include "core/parts.h"

typedef enum {
    S_MAIN, S_BACKUPS, S_PARTS,                              // list screens
    S_CONFIRM_INSTALL, S_CONFIRM_REMOVE, S_CONFIRM_RESTORE, S_CONFIRM_DELETE,   // two-button dialogs
    S_PROGRESS, S_RESTART, S_ERROR, S_INFO                   // one-button dialogs (S_INFO: a note)
} Screen;

enum { MAIN_INSTALL, MAIN_RESTORE, MAIN_REMOVE, MAIN_ABOUT, MAIN_EXIT, MAIN_COUNT };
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
    bool pro;                        // sdmc:/2on1/ns2 exists: Pro rows are shown (only then)
    bool pro_ok;                     // and every file passed the check (else one status row)
    const Ns2Report *ns2;
    bool light;                      // the console's light theme
    unsigned frame;                  // animation clock (60 per second)
} View;

void screens_draw(const View *v);
// Touch: index of the list item or dialog button under (x, y), or -1.
int screens_hit(const View *v, int x, int y);
// Parts screen rows: the layout parts, the Pro parts (or a status row) when v->pro, Install.
int screens_parts_count(const View *v);
int screens_parts_item(const View *v, int row);   // PART_* or ITEM_*
// Screen a dialog sits on.
Screen screens_under(Screen s);
