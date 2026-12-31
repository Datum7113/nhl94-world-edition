// NHL94Recomp GameSpec hook. Compiled into NHL94Recomp when
// NHL94_WORLD_EDITION=ON. Injects the selected Core 7 clubs into g_rom after
// glue_init copies the cartridge image and before the game fiber runs.

#include "nhl94_world/nhl94_bugfix_hook.h"
#include "nhl94_world/nhl94_rink_art.h"
#include "nhl94_world/nhl94_rom.hpp"
#include "nhl94_world/nhl94_world_bridge.h"
#include "nhl94_world/season.hpp"
#include "nhl94_world/world_db.hpp"

/* genesis_runtime.h is a C header with no extern "C" guard. Including it from
 * C++ without this block makes MSVC mangle g_rom (and every other runner
 * symbol) while glue.c defines the unmangled C name. GCC does not mangle
 * global variables, so a Linux link can succeed and a VS 2022 link fails. */
extern "C" {
#include "genesis_runtime.h"
}

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef _WIN32
#include <windows.h>
#else
#include <unistd.h>
#endif

extern "C" const char* nhl94_world_season_save_path(void);

namespace {

char g_exe_dir[1024];
char g_ini_path[1200];
bool g_skip_boot = false;
bool g_skip_done = false;
uint8_t g_pad_override = 0;
int g_pulse_frames = 0;
uint64_t g_skip_started = 0;

void init_exe_dir() {
    g_exe_dir[0] = '\0';
#ifdef _WIN32
    char path[1024];
    const DWORD n = GetModuleFileNameA(NULL, path, sizeof(path));
    if (n == 0 || n >= sizeof(path)) {
        return;
    }
    char* slash = strrchr(path, '\\');
    char* fwd = strrchr(path, '/');
    if (fwd && (!slash || fwd > slash)) {
        slash = fwd;
    }
    if (!slash) {
        return;
    }
    slash[1] = '\0';
    strncpy(g_exe_dir, path, sizeof(g_exe_dir) - 1);
#else
    char path[1024];
    const ssize_t n = readlink("/proc/self/exe", path, sizeof(path) - 1);
    if (n <= 0) {
        return;
    }
    path[n] = '\0';
    char* slash = strrchr(path, '/');
    if (!slash) {
        return;
    }
    slash[1] = '\0';
    strncpy(g_exe_dir, path, sizeof(g_exe_dir) - 1);
#endif
}

bool file_exists(const char* path) {
    FILE* file = fopen(path, "rb");
    if (!file) {
        return false;
    }
    fclose(file);
    return true;
}

void join_path(char* out, size_t out_len, const char* dir, const char* name) {
    snprintf(out, out_len, "%s%s", dir, name);
}

uint32_t ram32(uint32_t addr) {
    return (static_cast<uint32_t>(g_ram[addr]) << 24) |
           (static_cast<uint32_t>(g_ram[addr + 1]) << 16) |
           (static_cast<uint32_t>(g_ram[addr + 2]) << 8) | static_cast<uint32_t>(g_ram[addr + 3]);
}

void write_ram16(uint32_t addr, uint16_t value) {
    g_ram[addr] = static_cast<uint8_t>(value >> 8);
    g_ram[addr + 1] = static_cast<uint8_t>(value & 0xFF);
}

uint16_t ram16(uint32_t addr) {
    return static_cast<uint16_t>((static_cast<uint16_t>(g_ram[addr]) << 8) | g_ram[addr + 1]);
}

// Played season games. Scores are the verified team-record words HmGoals
// $C6DA and AwGoals $CA3E. The game is treated as over once period gsp
// $C466 is at least 2, the clock $C468 has reached 0, and the score has
// stayed still long enough that overtime or a shootout is no longer coming.
bool g_season_watch = false;
bool g_season_saved = false;
int g_season_stable = 0;
int g_season_last_home = -1;
int g_season_last_away = -1;

void season_watch_result() {
    if (!g_season_watch || g_season_saved) {
        return;
    }
    const int home = ram16(0xC6DAu);
    const int away = ram16(0xCA3Eu);
    const int period = ram16(0xC466u);
    const int clock = ram16(0xC468u);
    if (period < 2 || clock != 0) {
        g_season_stable = 0;
        g_season_last_home = home;
        g_season_last_away = away;
        return;
    }
    if (home == g_season_last_home && away == g_season_last_away) {
        ++g_season_stable;
    } else {
        g_season_stable = 0;
        g_season_last_home = home;
        g_season_last_away = away;
    }
    const int wait = home == away ? 900 : 180;
    if (g_season_stable < wait) {
        return;
    }

    nhl94_world::SeasonState state;
    std::string error;
    const char* save = nhl94_world_season_save_path();
    if (!nhl94_world::season_read(save, state, error) || state.in_progress_id < 0) {
        g_season_saved = true;
        return;
    }
    bool mode_ok = false;
    const nhl94_world::LoadResult loaded = nhl94_world::load_league_directory(
        nhl94_world_selection_data_dir(), nhl94_world::RatingScaleMode::WorldAbsolute);
    (void)mode_ok;
    if (!loaded.ok) {
        fprintf(stderr, "world edition: season result not saved: %s\n", loaded.error.c_str());
        return;
    }
    const int shots_home = ram16(0xC6CEu);
    const int shots_away = ram16(0xCA32u);
    if (!nhl94_world::season_finish_played_game(loaded.db, state, state.in_progress_id, home, away,
                                                shots_home, shots_away, save, error)) {
        fprintf(stderr, "world edition: season result not saved: %s\n", error.c_str());
        return;
    }
    g_season_saved = true;
    fprintf(stderr,
            "world edition: season result saved, %d-%d. Start the game again to return to the season hub.\n",
            home, away);
}


void apply_menu_words_to_wram() {
    int play_mode = 0;
    int players = 1;
    int period = 1;
    int goalies = 0;
    int records = 1;
    int penalties = 0;
    int lines = 1;
    nhl94_world_menu_options(&play_mode, &players, &period, &goalies, &records, &penalties, &lines);
    // Season is a World Edition mode. The cartridge still plays one Exhibition game.
    write_ram16(nhl94_world::kMenuOptionsWram, static_cast<uint16_t>(play_mode == 100 ? 0 : play_mode));
    write_ram16(nhl94_world::kMenuOptionsWram + 2, static_cast<uint16_t>(players));
    write_ram16(nhl94_world::kMenuTeam1Wram, 0);
    write_ram16(nhl94_world::kMenuTeam2Wram, 1);
    write_ram16(nhl94_world::kMenuOptionsWram + 8, static_cast<uint16_t>(period));
    write_ram16(nhl94_world::kMenuOptionsWram + 10, static_cast<uint16_t>(goalies));
    write_ram16(nhl94_world::kMenuOptionsWram + 12, static_cast<uint16_t>(records));
    write_ram16(nhl94_world::kMenuOptionsWram + 14, static_cast<uint16_t>(penalties));
    write_ram16(nhl94_world::kMenuOptionsWram + 16, static_cast<uint16_t>(lines));
    write_ram16(nhl94_world::kHomeTeamWram, 0);
    write_ram16(nhl94_world::kVisTeamWram, 1);
}

bool inject_now() {
    char err[1024];
    uint32_t home_addr = 0;
    uint32_t away_addr = 0;
    int home_players = 0;
    int away_players = 0;
    if (!nhl94_world_inject_selected(g_rom, 0x400000u, &home_addr, &away_addr, &home_players,
                                     &away_players, err, (int)sizeof(err))) {
        fprintf(stderr, "world edition: %s\n", err);
        return false;
    }
    fprintf(stderr,
            "world edition: %s injected into slots, %d and %d players, blocks $%06X and $%06X\n",
            nhl94_world_selection_summary(), home_players, away_players, home_addr, away_addr);
    return true;
}

void arm_pregame_skip() {
    g_skip_boot = true;
    g_skip_done = false;
    g_skip_started = 0;
    g_pulse_frames = 0;
    fprintf(stderr, "world edition: Start Game jumps to the pre-game screen.\n");
}

}  // namespace

extern "C" int nhl94_world_run_team_picker(void);
extern "C" int nhl94_world_run_main_menu(void);
extern "C" int nhl94_world_run_season(int continue_existing);
extern "C" int nhl94_world_season_save_exists(void);
extern "C" const char* nhl94_world_season_save_path(void);
extern "C" void nhl94_world_set_game_windows_visible(int visible);

extern "C" int nhl94_world_recomp_handle_arg(const char* key, const char* val) {
    return nhl94_world_apply_selection_arg(key, val);
}

extern "C" uint8_t nhl94_world_pad_override(int player) {
    if (player != 0 || !g_skip_boot || g_skip_done) {
        return 0;
    }
    return g_pad_override;
}

extern "C" int nhl94_world_skip_boot_screens(void) {
    return (g_skip_boot && !g_skip_done) ? 1 : 0;
}

extern "C" void nhl94_world_recomp_on_frame_pre(uint64_t frame_count) {
    // Hide slot art before this frame is drawn. The game can upload the
    // 1994 tiles again during the frame, so the post hook repeats the hide.
    nhl94_world_apply_rink_art();
    if (!g_skip_boot || g_skip_done) {
        g_pad_override = 0;
        return;
    }
    if (g_skip_started == 0) {
        g_skip_started = frame_count;
        nhl94_world_set_game_windows_visible(0);
    }
    const uint32_t screen = ram32(nhl94_world::kVblankPtrWram);
    if (screen == nhl94_world::kPregameVblank) {
        apply_menu_words_to_wram();
        g_pad_override = 0;
        g_skip_done = true;
        nhl94_world_set_game_windows_visible(1);
        fprintf(stderr, "world edition: pre-game screen is ready\n");
        return;
    }
    if (frame_count > g_skip_started + 2400) {
        g_pad_override = 0;
        g_skip_done = true;
        nhl94_world_set_game_windows_visible(1);
        fprintf(stderr, "world edition: pre-game skip timed out\n");
        return;
    }
    if (screen == nhl94_world::kTeamSelectVblank || screen == nhl94_world::kMatchupVblank) {
        apply_menu_words_to_wram();
    }
    // Pulse Start. The 1994 boot reaches team select, the matchup card, then
    // the pre-game menu with Start alone.
    if (frame_count < 90) {
        g_pad_override = 0;
        return;
    }
    g_pulse_frames = (g_pulse_frames + 1) % 12;
    g_pad_override = g_pulse_frames < 4 ? 0x80 : 0;
}

extern "C" void nhl94_world_recomp_on_frame_post(uint64_t frame_count) {
    (void)frame_count;
    nhl94_world_apply_rink_art();
    season_watch_result();
    if (g_skip_boot && !g_skip_done &&
        ram32(nhl94_world::kVblankPtrWram) == nhl94_world::kPregameVblank) {
        apply_menu_words_to_wram();
    }
}

extern "C" void nhl94_world_recomp_on_post_reset(void) {
#ifdef _WIN32
    SetConsoleOutputCP(CP_UTF8);
    SetConsoleCP(CP_UTF8);
#endif
    init_exe_dir();
    g_ini_path[0] = '\0';

    const char* ini_candidates[3] = {"world_edition.ini", nullptr, nullptr};
    char exe_ini[1200];
    if (g_exe_dir[0]) {
        join_path(exe_ini, sizeof(exe_ini), g_exe_dir, "world_edition.ini");
        ini_candidates[1] = exe_ini;
    }
    /* --world-off still applies the original-game crash fixes. A missing or
     * malformed ini does not block that boot. */
    if (!nhl94_world_selection_enabled()) {
        char patch_err[256];
        if (!nhl94_world_apply_bugfix_patches(g_rom, 0x400000u, nhl94_world_classic_quirks(),
                                              patch_err, (int)sizeof(patch_err))) {
            fprintf(stderr, "world edition: %s\n", patch_err);
            exit(1);
        }
        fprintf(stderr, "world edition: disabled; booting the unmodified cartridge image\n");
        return;
    }

    const char* loaded_ini = nullptr;
    for (const char* candidate : ini_candidates) {
        if (candidate && file_exists(candidate)) {
            loaded_ini = candidate;
            break;
        }
    }
    if (loaded_ini) {
        char err[512];
        if (!nhl94_world_load_selection_ini(loaded_ini, err, (int)sizeof(err))) {
            fprintf(stderr, "world edition: %s\n", err);
            exit(1);
        }
        strncpy(g_ini_path, loaded_ini, sizeof(g_ini_path) - 1);
        fprintf(stderr, "world edition: loaded %s\n", loaded_ini);
    }
    if (!nhl94_world_selection_enabled()) {
        fprintf(stderr, "world edition: disabled; booting the unmodified cartridge image\n");
        return;
    }

    if (!file_exists("data/leagues/nhl_2025_26.json")) {
        char exe_probe[1200] = "";
        char exe_data[1200];
        if (g_exe_dir[0]) {
            join_path(exe_probe, sizeof(exe_probe), g_exe_dir, "data/leagues/nhl_2025_26.json");
            if (file_exists(exe_probe)) {
                join_path(exe_data, sizeof(exe_data), g_exe_dir, "data/leagues");
                nhl94_world_set_selection_data_dir(exe_data);
            }
        }
#ifdef NHL94_WORLD_LEAGUE_DIR
        if (!exe_probe[0] || !file_exists(exe_probe)) {
            nhl94_world_set_selection_data_dir(NHL94_WORLD_LEAGUE_DIR);
        }
#endif
    }

    if (nhl94_world_classic_menus()) {
        if (nhl94_world_picker_enabled() && !nhl94_world_clubs_locked_by_cli()) {
            if (!nhl94_world_run_team_picker()) {
                fprintf(stderr, "world edition: picker did not choose a match\n");
                exit(1);
            }
        }
        if (!inject_now()) {
            exit(1);
        }
        {
            char patch_err[256];
            if (!nhl94_world_apply_bugfix_patches(g_rom, 0x400000u, nhl94_world_classic_quirks(),
                                                  patch_err, (int)sizeof(patch_err))) {
                fprintf(stderr, "world edition: %s\n", patch_err);
                exit(1);
            }
        }
        fprintf(stderr,
                "world edition: classic menus. The 1994 team screen opens on the picked clubs.\n");
        return;
    }

    bool season_match = false;
    if (!nhl94_world_quick_start() && !std::getenv("NHL94_MENU_AUTO") &&
        nhl94_world_season_save_exists()) {
        season_match = nhl94_world_run_season(1) != 0;
    }
    if (!season_match && !nhl94_world_quick_start() && !std::getenv("NHL94_MENU_AUTO")) {
        if (!nhl94_world_run_main_menu()) {
            fprintf(stderr, "world edition: main menu did not start a match\n");
            exit(1);
        }
    } else if (!season_match && std::getenv("NHL94_MENU_AUTO") && !nhl94_world_quick_start()) {
        if (!nhl94_world_run_main_menu()) {
            fprintf(stderr, "world edition: main menu did not start a match\n");
            exit(1);
        }
    }
    if (season_match || nhl94_world_season_save_exists()) {
        nhl94_world::SeasonState pending;
        std::string pending_error;
        if (nhl94_world::season_read(nhl94_world_season_save_path(), pending, pending_error) &&
            pending.in_progress_id >= 0) {
            g_season_watch = true;
        }
    }

    if (!inject_now()) {
        exit(1);
    }
    {
        char patch_err[256];
        if (!nhl94_world_apply_bugfix_patches(g_rom, 0x400000u, nhl94_world_classic_quirks(),
                                              patch_err, (int)sizeof(patch_err))) {
            fprintf(stderr, "world edition: %s\n", patch_err);
            exit(1);
        }
    }
    if (g_ini_path[0]) {
        char err[512];
        if (!nhl94_world_save_selection_ini(g_ini_path, err, (int)sizeof(err))) {
            fprintf(stderr, "world edition: could not save %s: %s\n", g_ini_path, err);
        }
    }
    arm_pregame_skip();
}
