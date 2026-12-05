// What the installer shows, drawn in the successor's System Settings style. Pure drawing from a
// View (no libnx), so tests/host_ui.c can render every screen to PNG on a PC.
#pragma once
#include <stdbool.h>

typedef enum {
    S_MAIN, S_BACKUPS,                                       // list screens
    S_CONFIRM_INSTALL, S_CONFIRM_REMOVE, S_CONFIRM_RESTORE, S_CONFIRM_DELETE,   // two-button dialogs
    S_PROGRESS, S_RESTART, S_ERROR                           // S_RESTART / S_ERROR: one-button dialogs
} Screen;

enum { MAIN_INSTALL, MAIN_RESTORE, MAIN_REMOVE, MAIN_ABOUT, MAIN_EXIT, MAIN_COUNT };
enum { STATE_SHOWN_NONE, STATE_SHOWN_BASIC, STATE_SHOWN_OTHER };

typedef struct {
    Screen screen;
    int sel;                         // main menu item
    int backup_sel, nbackups;
    const char (*backups)[32];       // "YYYYMMDD-HHMMSS", newest first
    int dsel;                        // dialog button: 0 = cancel (left), 1 = confirm (right)
    const char *fw;                  // "23.5.0"
    bool fw_ok;
    int state;                       // STATE_SHOWN_*
    const char *message;             // dialog / error text ('\n' separated)
    bool fatal;                      // error dialog closes the app
    const char *ptitle, *pwhat;      // progress
    int pdone, ptotal;
    bool light;                      // the console's light theme
    unsigned frame;                  // animation clock (60 per second)
} View;

void screens_draw(const View *v);
// Touch: index of the list item or dialog button under (x, y), or -1.
int screens_hit(const View *v, int x, int y);
// Screen a dialog sits on.
Screen screens_under(Screen s);
