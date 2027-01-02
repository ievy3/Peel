/* SPDX-License-Identifier: GPL-3.0-or-later */
/* C interface of azahar_libretro.so for reading game memory (ach/peel_memory_core.inc).
 * Optional: a core built without it has neither symbol, so find them with dlsym. Call them
 * between retro_run calls, on the thread that calls retro_run. */
#ifndef PEEL_MEMORY_H
#define PEEL_MEMORY_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* The title ID of the running game, or 0 while there is none (also during its first frames). */
uint64_t peel_game_title_v1(void);

/* Copies `size` bytes (1 to 1 MiB) at `address`, a virtual address of the game's process, to
 * `out`. Bytes that are not mapped are written as 0. Returns 0, or PEEL_BUSY (no game runs),
 * PEEL_BAD_ARGUMENT or PEEL_INTERNAL of peel_api.h; `out` is only filled for 0. */
int peel_memory_read_v1(uint32_t address, void* out, uint32_t size);

#ifdef __cplusplus
}
#endif

#endif
