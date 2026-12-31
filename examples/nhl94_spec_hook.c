/*
 * Drop-in notes for NHL94Recomp/game/nhl94_spec.c
 *
 * 1. Link libnhl94_world into the NHL94Recomp target.
 * 2. Include nhl94_world_bridge.h.
 * 3. After the runner loads the user's NHL94.bin into g_rom, call:
 *
 *      char err[256];
 *      nhl94_world_load_json("data/sample/world_2025_26_sample.json", err, sizeof err);
 *      uint32_t home_addr = 0, away_addr = 0;
 *      nhl94_world_inject_match(g_rom, 0x100000, "tor", "mtl", 0, 1, 0,
 *                              &home_addr, &away_addr, err, sizeof err);
 *      nhl94_world_apply_wram(g_ram, 0x10000, 0, 1, home_addr, away_addr, err, sizeof err);
 *
 * 4. Assign GameSpec hooks:
 *      .on_post_reset = nhl94_world_on_post_reset;
 *      .handle_arg    = nhl94_world_handle_arg;
 *
 * Scratch placement and palette layout were verified against CRC32 9438F5DD.
 * See docs/MAINTAINER_REVIEW.md. Do not distribute a playable build. A local
 * build contains code translated from the user's ROM.
 */

#include "nhl94_world/nhl94_world_bridge.h"
