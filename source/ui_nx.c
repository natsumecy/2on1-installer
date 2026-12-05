// Console side of the UI: libnx framebuffer + the shared system fonts.
#include <switch.h>
#include "ui.h"
#include "ui_nx.h"

static Framebuffer g_fb;

bool ui_nx_init(void) {
    if (R_FAILED(framebufferCreate(&g_fb, nwindowGetDefault(), UI_W, UI_H, PIXEL_FORMAT_RGBA_8888, 2))) return false;
    framebufferMakeLinear(&g_fb);
    PlFontData font, ext;
    if (R_FAILED(plInitialize(PlServiceType_User)) || R_FAILED(plGetSharedFontByType(&font, PlSharedFontType_Standard))) return false;
    bool have_ext = R_SUCCEEDED(plGetSharedFontByType(&ext, PlSharedFontType_NintendoExt));
    if (!ui_font(font.address, have_ext ? ext.address : NULL)) return false;
    PlFontData zh;
    if (R_SUCCEEDED(plGetSharedFontByType(&zh, PlSharedFontType_ChineseSimplified))) ui_font_zh(zh.address);
    return true;
}

void ui_nx_exit(void) {
    ui_font_free();
    plExit();
    framebufferClose(&g_fb);
}

void ui_nx_begin(void) {
    u32 stride;
    u32 *px = framebufferBegin(&g_fb, &stride);
    ui_target(px, stride / 4);
}

void ui_nx_end(void) { framebufferEnd(&g_fb); }
