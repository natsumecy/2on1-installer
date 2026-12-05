#pragma once
#include "keys.h"

// Derive the NCA keys on the console, without prod.keys: read the key sources
// from FS's memory (found by SHA-256), then let SPL turn them into keys.
// Messages go to log[] (FS I/O is not allowed while FS is being debugged).
bool keys_derive(Keys *k, char *log, size_t log_size);
