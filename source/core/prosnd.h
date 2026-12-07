// 2on1 UI Pro sounds: the successor's sounds (from the user's own BARS archives) put into the
// first-generation sound files, byte for byte as 2on1-ui builds them (twoonone/patches/sounds.py).
//  - qlaunch.bfsar (HOME), myPage.bfsar (user page) and netConnect.bfsar (Wi-Fi settings) keep their exact size: each replaced wave is
//    re-encoded as an FWAV at the loudness of the stock wave and the wave archive is rebuilt in place.
//  - the overlay's notification / quick settings sounds are plain 48 kHz mono PCM16 files.
// Inputs are decompressed BARS (ns2_unzstd). Outputs are malloc'd; *why explains a failure.
#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

bool prosnd_qlaunch(const uint8_t *stock, size_t n, const uint8_t *sys_bars, size_t bn,
                    uint8_t **out, const char **why);
bool prosnd_mypage(const uint8_t *stock, size_t n, const uint8_t *sys_bars, size_t bn,
                   uint8_t **out, const char **why);
bool prosnd_netconnect(const uint8_t *stock, size_t n, const uint8_t *sys_bars, size_t bn,
                       uint8_t **out, const char **why);

// overlay sound files: sound/<name>.raw of 010000000000100C
int prosnd_overlay_count(void);
const char *prosnd_overlay_name(int i);
bool prosnd_overlay(int i, const uint8_t *stock, size_t n, const uint8_t *ovl_bars, size_t bn,
                    uint8_t **out, size_t *on, const char **why);
