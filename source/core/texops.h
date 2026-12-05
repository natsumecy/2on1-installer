#pragma once
#include "buf.h"

// Texture operations that need the console's own stock pixels (see tools/mkpack.py). Each reads
// texture `name` from the stock BNTX and writes the result into the same texture of `out` (the
// template BNTX from the pack, whose header already has the output size and format).
enum {
    TEXOP_OVL_WHITE = 1,     // notification icons: keep the white part (overlay_icons.icons)
    TEXOP_CARD_ROUND = 2,    // virtual game card silhouettes: rounded corners (game_card.round_mono)
    TEXOP_LAUNCH_GLOW = 3,   // launch glow with rounded corners (launch_effect.rebuild)
    TEXOP_VGC_CELL0 = 4,     // start ring atlas: cell 0 = re-encoded stock ring (nav_rings.atlas)
    TEXOP_MII_LOGO = 5,      // Settings Mii logo on transparent background (logos.mii)
    TEXOP_AMIIBO_LOGO = 6,   // Settings amiibo logo: letters mask + marks (logos.amiibo)
    TEXOP_NS2 = 16,          // Pro icons: drawn from the user's successor icons (ns2art.c)
};
struct Ns2Art;
// The pictures TEXOP_NS2 writes (NULL: TEXOP_NS2 fails).
void texops_set_art(const struct Ns2Art *a);

bool texop_apply(int op, const char *name, const uint8_t *stock, size_t stock_n, uint8_t *out, size_t out_n, const char **why);
