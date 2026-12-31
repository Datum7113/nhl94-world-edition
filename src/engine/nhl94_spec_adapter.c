/*
 * Example adapter: how NHL94Recomp's game/nhl94_spec.c can call the native
 * world-league layer before a match.
 *
 * This file compiles on its own for the unit tests. When linking into
 * NHL94Recomp, include game_spec.h / genesis_runtime.h and point the GameSpec
 * hooks at these functions. g_rom is the 4 MB ROM map ($000000..$3FFFFF);
 * the cartridge image is the first 1 MB. g_ram is the 64 KB WRAM window
 * at $FF0000.
 *
 * Suggested wiring in nhl94_spec.c:
 *
 *   .on_post_reset = nhl94_world_on_post_reset,
 *   .on_frame_pre  = nhl94_world_on_frame_pre,
 *   .handle_arg    = nhl94_world_handle_arg,
 *   .arg_usage     = "--world-json <path> --home-team <id> --away-team <id>",
 *
 * Team injection overwrites the target slots in place when the encoded blocks
 * fit, otherwise it uses the verified 0xFF tail at $0FFB10. When the buffer
 * includes the runtime map past $100000, full 26-man blocks go there.
 * $0E0000 is live ROM data on CRC32 9438F5DD and must not be used as scratch.
 */

#include "nhl94_world/nhl94_world_bridge.h"

#include <stdio.h>
#include <string.h>

/* Host-side copies used by the unit-test harness. The recomp runner owns the
 * real g_rom / g_ram symbols; the adapter talks to those through the inject
 * helpers once it is linked into NHL94Recomp. */
static char g_world_json[512] = "data/sample/world_2025_26_sample.json";
static char g_home_team[64] = "tor";
static char g_away_team[64] = "mtl";
static int g_world_ready = 0;

int nhl94_world_handle_arg(const char* key, const char* val) {
    if (!key || !val) {
        return 0;
    }
    if (strcmp(key, "--world-json") == 0) {
        strncpy(g_world_json, val, sizeof(g_world_json) - 1);
        return 1;
    }
    if (strcmp(key, "--home-team") == 0) {
        strncpy(g_home_team, val, sizeof(g_home_team) - 1);
        return 1;
    }
    if (strcmp(key, "--away-team") == 0) {
        strncpy(g_away_team, val, sizeof(g_away_team) - 1);
        return 1;
    }
    return 0;
}

int nhl94_world_prepare_match(uint8_t* rom, size_t rom_size, uint8_t* wram, size_t wram_size) {
    char err[256];
    if (!nhl94_world_load_json(g_world_json, err, (int)sizeof(err))) {
        fprintf(stderr, "world json: %s\n", err);
        return 0;
    }
    uint32_t home_addr = 0;
    uint32_t away_addr = 0;
    if (!nhl94_world_inject_match(rom, rom_size, g_home_team, g_away_team, 0, 1, 0, &home_addr,
                                  &away_addr, err, (int)sizeof(err))) {
        fprintf(stderr, "inject: %s\n", err);
        return 0;
    }
    if (wram && wram_size) {
        if (!nhl94_world_apply_wram(wram, wram_size, 0, 1, home_addr, away_addr, err,
                                    (int)sizeof(err))) {
            fprintf(stderr, "wram: %s\n", err);
            return 0;
        }
    }
    g_world_ready = 1;
    return 1;
}

void nhl94_world_on_post_reset(void) {
    /* Real hook body, once linked against genesis_runtime.h:
     *   nhl94_world_prepare_match(g_rom, 0x100000, g_ram, 0x10000);
     * Left as a stub here so this translation unit stays independent of the
     * recompiler headers and of any ROM dump. */
    (void)g_world_ready;
}

void nhl94_world_on_frame_pre(unsigned long long frame_count) {
    (void)frame_count;
    /* Later: watch HomeTeam ($FFC330) / VisTeam ($FFC332) and inject when the
     * setup screen commits a matchup. */
}
