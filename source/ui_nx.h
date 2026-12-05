#pragma once
#include <stdbool.h>
bool ui_nx_init(void);
void ui_nx_exit(void);
void ui_nx_begin(void);                  // start a frame on the framebuffer (then draw with ui_*)
void ui_nx_end(void);
