// On-screen text in English, Simplified Chinese, Japanese, German and French. The language follows the console's
// system language unless one is chosen in the app (saved in sdmc:/switch/2on1/settings.txt).
// Formats keep the same arguments in the same order in every language.
#pragma once

typedef enum { LANG_EN, LANG_ZH, LANG_JA, LANG_DE, LANG_FR, LANG_COUNT } Lang;

typedef enum {
    T_APP, T_TITLE_PARTS, T_TITLE_BACKUPS,
    // main menu
    T_MAIN_INSTALL, T_MAIN_RESTORE, T_MAIN_REMOVE,
    T_HELP_INSTALL, T_HELP_RESTORE, T_HELP_REMOVE,
    T_ABOUT,
    // footer hints
    T_HINT_ABOUT, T_HINT_OPEN, T_HINT_EXIT, T_HINT_BACK, T_HINT_INSTALL, T_HINT_CHOOSE, T_HINT_DETAILS,
    T_HINT_DELETE, T_HINT_RESTORE, T_HINT_LANGUAGE, T_HINT_SELECT,
    // status card
    T_ST_SYSTEM, T_ST_2ON1, T_ST_BACKUPS, T_ST_NOT_INSTALLED, T_ST_INSTALLED, T_ST_OTHER, T_ST_UNTESTED,
    // parts screen: names and help in PART_* order
    T_PN_BASE, T_PN_HOME, T_PN_LOCK, T_PN_SETTINGS, T_PN_USER, T_PN_QUICK, T_PN_NOTIFY, T_PN_POWER,
    T_PN_CONTROLLER, T_PN_ALBUM, T_PN_KEYBOARD, T_PN_USERSEL, T_PN_OTHER, T_PN_SND_HOME, T_PN_SND_USER,
    T_PN_SND_OVERLAY, T_PN_ICONS, T_PN_HUD,
    T_PH_BASE, T_PH_HOME, T_PH_LOCK, T_PH_SETTINGS, T_PH_USER, T_PH_QUICK, T_PH_NOTIFY, T_PH_POWER,
    T_PH_CONTROLLER, T_PH_ALBUM, T_PH_KEYBOARD, T_PH_USERSEL, T_PH_OTHER, T_PH_SND_HOME, T_PH_SND_USER,
    T_PH_SND_OVERLAY, T_PH_ICONS, T_PH_HUD,
    T_ROW_INSTALL, T_NS2_FILES, T_NS2_ATTENTION, T_NS2_IN_FOLDER,
    T_NS2_HUD_FONT, T_NS2_LAYOUT, T_NS2_SYS_SND, T_NS2_OVL_SND, T_NS2_OK, T_NS2_TEX_MISSING, T_NS2_SND_MISSING,
    T_NS2_INTRO, T_NS2_OUTRO, T_NS2_LINE,
    // parts screen: Install pane
    T_PANE_INSTALL, T_PANE_EVERY, T_PANE_SOME, T_PANE_SOUNDS_ONLY, T_PANE_NOTHING, T_PANE_TEXT,
    T_PANE_WITH_LOOK_SOUNDS, T_PANE_WITH_LOOK, T_PANE_AND_SOUNDS,
    // backups screen
    T_BK_NONE, T_BK_NONE_HELP, T_BK_HELP, T_BK_MADE_ON, T_BK_NOT_RECORDED, T_BK_NOW_RUNS, T_BK_OLDER_APP,
    // dialogs: buttons
    T_BTN_CANCEL, T_BTN_INSTALL, T_BTN_REMOVE, T_BTN_RESTORE, T_BTN_DELETE, T_BTN_RESTART, T_BTN_CLOSE, T_BTN_OK,
    // dialogs: install
    T_CHOOSE_SCREEN, T_CHOOSE_SCREEN_PRO,
    T_CF_BUILD, T_CF_ALL, T_CF_SOME, T_CF_SOUNDS, T_CF_WITH_LOOK_SOUNDS, T_CF_WITH_LOOK, T_CF_AND_SOUNDS,
    T_CF_NONE, T_CF_BASIC, T_CF_OTHER, T_CF_RESTARTS,
    // dialogs: remove / restore / delete
    T_CF_REMOVE, T_CF_RESTORE, T_CF_RESTORE_UNKNOWN, T_CF_RESTORE_OTHER, T_CF_DELETE, T_DELETE_FAILED,
    // progress and results
    T_PR_INSTALLING, T_PR_REMOVING, T_PR_RESTORING, T_PR_PREPARING, T_PR_ICONS, T_PR_KEYS, T_PR_NS2, T_PR_WAIT,
    T_DONE_INSTALL, T_DONE_REMOVE, T_DONE_RESTORE, T_DONE_RESTART, T_DONE_BACKUP,
    // errors found by this app
    T_ERR_SOUNDS, T_ERR_LAYOUT, T_ERR_FONT, T_ERR_NO_PACK, T_ERR_BAD_PACK, T_ERR_STORAGE, T_ERR_KEYS, T_ERR_STOCK,
    // language picker
    T_LANG_TITLE, T_LANG_AUTO,
    // first-run disclaimer
    T_DISCLAIMER, T_BTN_AGREE, T_BTN_QUIT,
    T_MOVED, T_MOVED_PART,                   // the old sdmc:/2on1 folder was moved (main.c)
    T_COUNT
} TextId;

void i18n_set(Lang l);
Lang i18n_get(void);
const char *tr(TextId id);
// A message from the core (errors, progress steps, file check notes), written in English there:
// its translation, or the message itself (file paths, unknown text).
const char *tr_msg(const char *english);
// A language's own name ("English", "简体中文", "日本語", "Deutsch", "Français").
const char *i18n_name(Lang l);
// Lang for a libnx SetLanguage value (anything else: English).
Lang i18n_from_system(int set_language);
// For tests: number of missing entries (0 = every text exists in every language).
int i18n_missing(void);
