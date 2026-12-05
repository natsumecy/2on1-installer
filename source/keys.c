#include <stdio.h>
#include <string.h>
#include <ctype.h>
#include "keys.h"

static int hexval(int c) {
    if (c >= '0' && c <= '9') return c - '0';
    c = tolower(c);
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    return -1;
}

static bool parse_hex(const char *s, u8 *out, size_t n) {
    for (size_t i = 0; i < n; i++) {
        int hi = hexval(s[2 * i]), lo = hexval(s[2 * i + 1]);
        if (hi < 0 || lo < 0) return false;
        out[i] = (u8)(hi << 4 | lo);
    }
    return hexval(s[2 * n]) < 0;           // exactly n bytes
}

bool keys_from_file(Keys *k, const char *path) {
    memset(k, 0, sizeof *k);
    FILE *f = fopen(path, "r");
    if (!f) return false;
    char line[512];
    while (fgets(line, sizeof line, f)) {
        char *eq = strchr(line, '=');
        if (!eq) continue;
        char *name = line, *val = eq + 1;
        char *e = eq;
        while (e > name && isspace((unsigned char)e[-1])) e--;
        *e = 0;
        while (isspace((unsigned char)*name)) name++;
        while (isspace((unsigned char)*val)) val++;
        for (char *p = name; *p; p++) *p = tolower((unsigned char)*p);
        unsigned gen;
        if (!strcmp(name, "header_key")) {
            k->have_header = parse_hex(val, k->header_key, 0x20);
        } else {
            static const char *const KINDS[3] = {"application", "ocean", "system"};
            for (int i = 0; i < 3; i++) {
                char fmt[48];
                snprintf(fmt, sizeof fmt, "key_area_key_%s_%%2x", KINDS[i]);
                if (sscanf(name, fmt, &gen) == 1 && gen < 0x20 &&
                    parse_hex(val, k->key_area_key[i][gen], 0x10))
                    k->have_kak[i] |= 1u << gen;
            }
        }
    }
    fclose(f);
    return k->have_header;
}

Result keys_decrypt_entry(const Keys *k, u8 index, u8 gen, const u8 *enc, u8 *out) {
    if (index > 2) return MAKERESULT(Module_Libnx, LibnxError_BadInput);
    if (k->spl) {
        if (!k->have_source[index]) return MAKERESULT(Module_Libnx, LibnxError_NotFound);
        u8 kek[0x10];
        Result rc = splCryptoGenerateAesKek(k->kaek_source[index], gen, 0, kek);
        if (R_FAILED(rc)) return rc;
        return splCryptoGenerateAesKey(kek, enc, out);
    }
    u8 g = gen ? gen - 1 : 0;
    if (!(k->have_kak[index] & (1u << g))) return MAKERESULT(Module_Libnx, LibnxError_NotFound);
    Aes128Context ecb;
    aes128ContextCreate(&ecb, k->key_area_key[index][g], false);
    aes128DecryptBlock(&ecb, out, enc);
    return 0;
}
