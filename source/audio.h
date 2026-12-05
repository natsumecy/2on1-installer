// UI sound effects: the console's own HOME sounds (from qlaunch.bfsar), mixed on a thread into audout.
#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

typedef enum { SND_NAVI, SND_DECIDE, SND_DIALOG, SND_FOCUS, SND_BACK, SND_LIMIT, SND_STARTUP, SND_COUNT } Sound;

bool audio_init(const uint8_t *bfsar, size_t n);    // decodes the sounds it finds; false = no audio
void audio_play(Sound s);
void audio_exit(void);
