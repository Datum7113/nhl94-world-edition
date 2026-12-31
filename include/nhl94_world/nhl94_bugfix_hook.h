#pragma once

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Runtime instruction hook. Returns 0 so the original instruction still runs.
 * Crash and flow fixes always apply. Quirk fixes apply when Classic Quirks
 * is Off. */
int nhl94_world_instruction_hook(uint32_t pc);

/* Apply the verified ROM-byte patches to the loaded image and repair both
 * checksums. classic_quirks 0 writes the fixed check byte; 1 leaves it. */
int nhl94_world_apply_bugfix_patches(uint8_t* rom, size_t rom_size, int classic_quirks, char* err,
                                     int err_len);

#ifdef __cplusplus
}
#endif
