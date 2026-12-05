// 2on1 UI Pro icons: every picture the full build draws from the successor's icon images, computed
// on the console from the user's own Boot.SystemApplet layout archive. Same arithmetic as 2on1-ui
// (patches/ns2_icons.py, header_icons.py, notification.py, game_card.py, navanim/*) so the result
// is identical to a PC build. Nothing here ships successor content.
#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define ART_CELL 64
enum { ART_CARDS = 5 };

typedef struct Ns2Art {
    // navigation icon atlases: only the cells that come from the successor's icons (64 x 64 each)
    uint8_t ctrl0[ART_CELL * ART_CELL], pvr0[ART_CELL * ART_CELL];
    uint8_t news0[ART_CELL * ART_CELL], news_fin[ART_CELL * ART_CELL];
    uint8_t vgc[15][ART_CELL * ART_CELL], pwr[11][ART_CELL * ART_CELL];
    uint8_t shop[6][ART_CELL * ART_CELL], splay[23][ART_CELL * ART_CELL];
    uint8_t nso[112 * 128];                              // 2x NSO mark (RdtIcoLR_00)
    uint8_t hdr_set[64 * 64], hdr_ctrl[64 * 64], hdr_album[64 * 64];   // screen header icons
    uint8_t ntf[83 * 42];                                // News header icon (EntIcoNews_00)
    uint8_t *card[ART_CARDS];                            // title balloon game cards, RGBA
    uint32_t card_w[ART_CARDS], card_h[ART_CARDS];
} Ns2Art;

extern const char *const ART_CARD_NAMES[ART_CARDS];       // successor texture names

// bntx: the __Combined.bntx of the (decompressed) Boot.SystemApplet archive.
bool ns2art_make(Ns2Art *a, const uint8_t *bntx, size_t n, const char **why);
void ns2art_free(Ns2Art *a);

// Writes the successor-derived part of texture `name` into the template BNTX `out` (the full
// build's BNTX with exactly those pixels blanked). False when `name` is not one of them.
bool ns2art_texture(const Ns2Art *a, const char *name, uint8_t *out, size_t out_n, const char **why);

// Debug / tests: the 64 x 56 icon alpha the build renders for icon i (ns2_icons.ICONS order).
bool ns2art_icon_alpha(const uint8_t *bntx, size_t n, int i, uint8_t out[56 * 64]);
