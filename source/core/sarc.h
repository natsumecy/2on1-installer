#pragma once
#include "buf.h"

typedef struct { const char *name; uint32_t start, end; } SarcEntry;   // offsets into the archive
typedef struct { const uint8_t *d; size_t n; uint32_t data; uint16_t count; SarcEntry *e; } Sarc;

// Parse a little-endian SARC (keeps pointers into d).
bool sarc_open(Sarc *s, const uint8_t *d, size_t n);
void sarc_close(Sarc *s);
int sarc_find(const Sarc *s, const char *name);
// Rebuild the archive with new contents (files[i]/sizes[i] in entry order; NULL = unchanged),
// keeping FAT order, names and each file's original alignment, as twoonone sarc.repack does.
bool sarc_repack(const Sarc *s, const uint8_t *const *files, const size_t *sizes, Buf *out);
