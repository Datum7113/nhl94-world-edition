#include "nhl94_world/nhl94_world_bridge.h"

#include "nhl94_world/genesis_color.hpp"
#include "nhl94_world/match_setup.hpp"
#include "nhl94_world/nhl94_rom.hpp"
#include "nhl94_world/rating_map.hpp"
#include "nhl94_world/rom_crc.hpp"
#include "nhl94_world/world_db.hpp"

#include <cstring>
#include <string>

namespace {

nhl94_world::WorldDatabase g_db;
bool g_loaded = false;
nhl94_world::WorldDatabase g_picker_db;
bool g_picker_loaded = false;
std::string g_picker_text;
nhl94_world::MatchSelection g_selection;
nhl94_world::MatchSelection g_cli_selection;
bool g_picker_enabled = true;
bool g_cli_home_league = false;
bool g_cli_home = false;
bool g_cli_away_league = false;
bool g_cli_away = false;
bool g_cli_rating_mode = false;
bool g_cli_data_dir = false;
bool g_cli_home_slot = false;
bool g_cli_away_slot = false;
bool g_cli_world_edition = false;
bool g_cli_play_mode = false;
bool g_cli_players = false;
bool g_cli_period = false;
bool g_cli_goalies = false;
bool g_cli_records = false;
bool g_cli_penalties = false;
bool g_cli_lines = false;
bool g_cli_quirks = false;
bool g_classic_menus = false;
bool g_quick_start = false;
std::string g_selection_summary;
std::string g_data_dir_cache;

void write_err(char* err, int err_len, const std::string& message) {
    if (!err || err_len <= 0) {
        return;
    }
    std::strncpy(err, message.c_str(), static_cast<std::size_t>(err_len - 1));
    err[err_len - 1] = '\0';
}

nhl94_world::MatchSelection resolved_selection() {
    nhl94_world::MatchSelection selection = g_selection;
    if (g_cli_home_league) {
        selection.home_league = g_cli_selection.home_league;
    }
    if (g_cli_home) {
        selection.home = g_cli_selection.home;
    }
    if (g_cli_away_league) {
        selection.away_league = g_cli_selection.away_league;
    }
    if (g_cli_away) {
        selection.away = g_cli_selection.away;
    }
    if (g_cli_rating_mode) {
        selection.rating_mode = g_cli_selection.rating_mode;
    }
    if (g_cli_data_dir) {
        selection.data_dir = g_cli_selection.data_dir;
    }
    if (g_cli_home_slot) {
        selection.home_slot = g_cli_selection.home_slot;
    }
    if (g_cli_away_slot) {
        selection.away_slot = g_cli_selection.away_slot;
    }
    if (g_cli_play_mode) {
        selection.play_mode = g_cli_selection.play_mode;
    }
    if (g_cli_players) {
        selection.players = g_cli_selection.players;
    }
    if (g_cli_period) {
        selection.period_length = g_cli_selection.period_length;
    }
    if (g_cli_goalies) {
        selection.goalies = g_cli_selection.goalies;
    }
    if (g_cli_records) {
        selection.user_records = g_cli_selection.user_records;
    }
    if (g_cli_penalties) {
        selection.penalties = g_cli_selection.penalties;
    }
    if (g_cli_lines) {
        selection.line_changes = g_cli_selection.line_changes;
    }
    if (g_cli_quirks) {
        selection.classic_quirks = g_cli_selection.classic_quirks;
    }
    return selection;
}

void copy_text(char* out, int out_len, const std::string& text) {
    if (!out || out_len <= 0) {
        return;
    }
    std::strncpy(out, text.c_str(), static_cast<std::size_t>(out_len - 1));
    out[out_len - 1] = '\0';
}

}  // namespace

extern "C" int nhl94_world_set_rating_scale_mode(int mode, char* err, int err_len) {
    if (mode != 0 && mode != 1) {
        write_err(err, err_len, "rating scale mode must be 0 (WorldAbsolute) or 1 (LeagueRelative)");
        return 0;
    }
    const nhl94_world::RatingScaleMode scale =
        mode == 1 ? nhl94_world::RatingScaleMode::LeagueRelative
                  : nhl94_world::RatingScaleMode::WorldAbsolute;
    nhl94_world::set_rating_scale_mode(scale);
    if (g_loaded) {
        nhl94_world::apply_rating_scale(g_db, scale);
    }
    write_err(err, err_len, "");
    return 1;
}

extern "C" int nhl94_world_rating_scale_mode(void) {
    return nhl94_world::current_rating_scale_mode() == nhl94_world::RatingScaleMode::LeagueRelative
               ? 1
               : 0;
}

extern "C" int nhl94_world_load_json(const char* path, char* err, int err_len) {
    if (!path) {
        write_err(err, err_len, "path is null");
        return 0;
    }
    const nhl94_world::LoadResult loaded = nhl94_world::load_world_json_file(path);
    if (!loaded.ok) {
        write_err(err, err_len, loaded.error);
        g_loaded = false;
        return 0;
    }
    g_db = loaded.db;
    g_loaded = true;
    write_err(err, err_len, "");
    return 1;
}

extern "C" int nhl94_world_inject_match(uint8_t* rom, size_t rom_size,
                                        const char* home_team_id, const char* away_team_id,
                                        int home_slot, int away_slot,
                                        uint32_t scratch_offset,
                                        uint32_t* home_block_addr, uint32_t* away_block_addr,
                                        char* err, int err_len) {
    if (!g_loaded) {
        write_err(err, err_len, "world database is not loaded");
        return 0;
    }
    const nhl94_world::Team* home = g_db.find_team(home_team_id ? home_team_id : "");
    const nhl94_world::Team* away = g_db.find_team(away_team_id ? away_team_id : "");
    if (!home || !away) {
        write_err(err, err_len, "home or away team id was not found");
        return 0;
    }
    const nhl94_world::InjectResult injected = nhl94_world::inject_match_teams(
        rom, rom_size, *home, *away, home_slot, away_slot,
        scratch_offset ? scratch_offset : nhl94_world::kDefaultScratchOffset);
    if (!injected.ok) {
        write_err(err, err_len, injected.error);
        return 0;
    }
    if (home_block_addr) {
        *home_block_addr = injected.home_block_addr;
    }
    if (away_block_addr) {
        *away_block_addr = injected.away_block_addr;
    }
    write_err(err, err_len, "");
    return 1;
}

extern "C" int nhl94_world_apply_wram(uint8_t* wram, size_t wram_size,
                                      int home_slot, int away_slot,
                                      uint32_t home_block_addr, uint32_t away_block_addr,
                                      char* err, int err_len) {
    std::string error;
    if (!nhl94_world::apply_wram_match(wram, wram_size, home_slot, away_slot, home_block_addr,
                                       away_block_addr, error)) {
        write_err(err, err_len, error);
        return 0;
    }
    write_err(err, err_len, "");
    return 1;
}

extern "C" uint16_t nhl94_world_rgb_to_cram(uint8_t r, uint8_t g, uint8_t b) {
    return nhl94_world::rgb888_to_genesis_cram(r, g, b);
}

extern "C" int nhl94_world_rom_identity_ok(const uint8_t* rom, size_t rom_size) {
    if (!rom || rom_size != nhl94_world::kNhl94RomSize) {
        return 0;
    }
    return nhl94_world::crc32_ieee(rom, rom_size) == nhl94_world::kNhl94RomCrc32 ? 1 : 0;
}

extern "C" int nhl94_world_apply_selection_arg(const char* key, const char* val) {
    const std::string flag = key ? key : "";
    if (flag == "--no-picker") {
        g_picker_enabled = false;
        return 1;
    }
    if (flag == "--picker") {
        g_picker_enabled = true;
        return 1;
    }
    if (flag == "--classic-menus") {
        g_classic_menus = true;
        return 1;
    }
    if (flag == "--quick-start") {
        g_quick_start = true;
        return 1;
    }
    if (flag == "--classic-quirks") {
        const char* text = (val && val[0]) ? val : "on";
        if (!nhl94_world::apply_match_arg(g_cli_selection, "classic_quirks", text)) {
            return 0;
        }
        g_cli_quirks = true;
        return 1;
    }
    if (!nhl94_world::apply_match_arg(g_cli_selection, key, val)) {
        return 0;
    }
    if (flag == "--home-league") {
        g_cli_home_league = true;
    } else if (flag == "--home") {
        g_cli_home = true;
    } else if (flag == "--away-league") {
        g_cli_away_league = true;
    } else if (flag == "--away") {
        g_cli_away = true;
    } else if (flag == "--rating-mode") {
        g_cli_rating_mode = true;
    } else if (flag == "--data-dir") {
        g_cli_data_dir = true;
    } else if (flag == "--home-slot") {
        g_cli_home_slot = true;
    } else if (flag == "--away-slot") {
        g_cli_away_slot = true;
    } else if (flag == "--world-off" || flag == "--world-edition") {
        g_cli_world_edition = true;
    } else if (flag == "--play-mode") {
        g_cli_play_mode = true;
    } else if (flag == "--players") {
        g_cli_players = true;
    } else if (flag == "--period-length") {
        g_cli_period = true;
    } else if (flag == "--goalies") {
        g_cli_goalies = true;
    } else if (flag == "--user-records") {
        g_cli_records = true;
    } else if (flag == "--penalties") {
        g_cli_penalties = true;
    } else if (flag == "--line-changes") {
        g_cli_lines = true;
    } else if (flag == "--classic-quirks" || flag == "classic_quirks") {
        g_cli_quirks = true;
    }
    return 1;
}

extern "C" int nhl94_world_load_selection_ini(const char* path, char* err, int err_len) {
    if (!path) {
        write_err(err, err_len, "ini path is null");
        return 0;
    }
    std::string error;
    if (!nhl94_world::load_match_ini(path, g_selection, error)) {
        write_err(err, err_len, error);
        return 0;
    }
    write_err(err, err_len, "");
    return 1;
}

extern "C" void nhl94_world_set_selection_data_dir(const char* path) {
    if (path && path[0]) {
        g_selection.data_dir = path;
    }
}

extern "C" int nhl94_world_selection_enabled(void) {
    if (g_cli_world_edition) {
        return g_cli_selection.enabled ? 1 : 0;
    }
    return g_selection.enabled ? 1 : 0;
}

extern "C" int nhl94_world_clubs_locked_by_cli(void) {
    return (g_cli_home && g_cli_away) ? 1 : 0;
}

extern "C" int nhl94_world_picker_enabled(void) {
    return g_picker_enabled ? 1 : 0;
}

extern "C" int nhl94_world_classic_menus(void) {
    return g_classic_menus ? 1 : 0;
}

extern "C" int nhl94_world_quick_start(void) {
    return (g_quick_start || !g_picker_enabled) ? 1 : 0;
}

extern "C" int nhl94_world_classic_quirks(void) {
    return resolved_selection().classic_quirks ? 1 : 0;
}

extern "C" void nhl94_world_set_classic_quirks(int on) {
    g_cli_selection.classic_quirks = on ? 1 : 0;
    g_cli_quirks = true;
}

extern "C" const char* nhl94_world_selection_data_dir(void) {
    g_data_dir_cache = resolved_selection().data_dir;
    return g_data_dir_cache.c_str();
}

extern "C" void nhl94_world_menu_options(int* play_mode, int* players, int* period_length,
                                         int* goalies, int* user_records, int* penalties,
                                         int* line_changes) {
    const nhl94_world::MatchSelection selection = resolved_selection();
    if (play_mode) {
        *play_mode = selection.play_mode;
    }
    if (players) {
        *players = selection.players;
    }
    if (period_length) {
        *period_length = selection.period_length;
    }
    if (goalies) {
        *goalies = selection.goalies;
    }
    if (user_records) {
        *user_records = selection.user_records;
    }
    if (penalties) {
        *penalties = selection.penalties;
    }
    if (line_changes) {
        *line_changes = selection.line_changes;
    }
}

extern "C" int nhl94_world_apply_menu_options(int play_mode, int players, int period_length,
                                              int goalies, int user_records, int penalties,
                                              int line_changes) {
    g_cli_selection.play_mode = play_mode;
    g_cli_selection.players = players;
    g_cli_selection.period_length = period_length;
    g_cli_selection.goalies = goalies;
    g_cli_selection.user_records = user_records;
    g_cli_selection.penalties = penalties;
    g_cli_selection.line_changes = line_changes;
    g_cli_play_mode = true;
    g_cli_players = true;
    g_cli_period = true;
    g_cli_goalies = true;
    g_cli_records = true;
    g_cli_penalties = true;
    g_cli_lines = true;
    return 1;
}

extern "C" int nhl94_world_save_selection_ini(const char* path, char* err, int err_len) {
    if (!path) {
        write_err(err, err_len, "ini path is null");
        return 0;
    }
    std::string error;
    if (!nhl94_world::save_match_ini(path, resolved_selection(), error)) {
        write_err(err, err_len, error);
        return 0;
    }
    write_err(err, err_len, "");
    return 1;
}

extern "C" int nhl94_world_prepare_picker(char* err, int err_len) {
    const nhl94_world::MatchSelection selection = resolved_selection();
    bool mode_ok = false;
    const nhl94_world::RatingScaleMode mode =
        nhl94_world::rating_mode_from_name(selection.rating_mode, mode_ok);
    if (!mode_ok) {
        write_err(err, err_len, "rating mode must be world or arcade");
        return 0;
    }
    const nhl94_world::LoadResult loaded =
        nhl94_world::load_league_directory(selection.data_dir, mode);
    if (!loaded.ok) {
        write_err(err, err_len, loaded.error);
        return 0;
    }
    g_picker_db = loaded.db;
    g_picker_loaded = true;
    write_err(err, err_len, "");
    return 1;
}

extern "C" int nhl94_world_picker_league_count(void) {
    return g_picker_loaded ? static_cast<int>(g_picker_db.leagues.size()) : 0;
}

extern "C" const char* nhl94_world_picker_league_id(int index) {
    if (!g_picker_loaded || index < 0 ||
        index >= static_cast<int>(g_picker_db.leagues.size())) {
        return "";
    }
    return g_picker_db.leagues[static_cast<std::size_t>(index)].id.c_str();
}

extern "C" const char* nhl94_world_picker_league_short(int index) {
    if (!g_picker_loaded || index < 0 ||
        index >= static_cast<int>(g_picker_db.leagues.size())) {
        return "";
    }
    const nhl94_world::League& league = g_picker_db.leagues[static_cast<std::size_t>(index)];
    return league.short_name.empty() ? league.id.c_str() : league.short_name.c_str();
}

extern "C" const char* nhl94_world_picker_league_name(int index) {
    if (!g_picker_loaded || index < 0 ||
        index >= static_cast<int>(g_picker_db.leagues.size())) {
        return "";
    }
    return g_picker_db.leagues[static_cast<std::size_t>(index)].name.c_str();
}

extern "C" int nhl94_world_picker_club_count(int league_index) {
    if (!g_picker_loaded || league_index < 0 ||
        league_index >= static_cast<int>(g_picker_db.leagues.size())) {
        return 0;
    }
    return static_cast<int>(
        g_picker_db.leagues[static_cast<std::size_t>(league_index)].teams.size());
}

extern "C" const char* nhl94_world_picker_club_abbrev(int league_index, int club_index) {
    if (club_index < 0 || club_index >= nhl94_world_picker_club_count(league_index)) {
        return "";
    }
    return g_picker_db.leagues[static_cast<std::size_t>(league_index)]
        .teams[static_cast<std::size_t>(club_index)]
        .abbrev.c_str();
}

extern "C" const char* nhl94_world_picker_club_city(int league_index, int club_index) {
    if (club_index < 0 || club_index >= nhl94_world_picker_club_count(league_index)) {
        return "";
    }
    return g_picker_db.leagues[static_cast<std::size_t>(league_index)]
        .teams[static_cast<std::size_t>(club_index)]
        .city.c_str();
}

extern "C" const char* nhl94_world_picker_club_name(int league_index, int club_index) {
    if (club_index < 0 || club_index >= nhl94_world_picker_club_count(league_index)) {
        return "";
    }
    return g_picker_db.leagues[static_cast<std::size_t>(league_index)]
        .teams[static_cast<std::size_t>(club_index)]
        .name.c_str();
}

extern "C" int nhl94_world_picker_club_badge(int league_index, int club_index,
                                             unsigned char fill_rgb[3],
                                             unsigned char border_rgb[3]) {
    if (!fill_rgb || !border_rgb || club_index < 0 ||
        club_index >= nhl94_world_picker_club_count(league_index)) {
        return 0;
    }
    const nhl94_world::Team& team =
        g_picker_db.leagues[static_cast<std::size_t>(league_index)]
            .teams[static_cast<std::size_t>(club_index)];
    const nhl94_world::Rgb888 border = team.has_accent_color ? team.accent_color : team.away_color;
    fill_rgb[0] = team.home_color.r;
    fill_rgb[1] = team.home_color.g;
    fill_rgb[2] = team.home_color.b;
    border_rgb[0] = border.r;
    border_rgb[1] = border.g;
    border_rgb[2] = border.b;
    return 1;
}

extern "C" const char* nhl94_world_picker_club_label(int league_index, int club_index) {
    if (club_index < 0 || club_index >= nhl94_world_picker_club_count(league_index)) {
        return "";
    }
    const nhl94_world::Team& team =
        g_picker_db.leagues[static_cast<std::size_t>(league_index)]
            .teams[static_cast<std::size_t>(club_index)];
    g_picker_text = team.abbrev + "  " + team.name;
    return g_picker_text.c_str();
}

extern "C" void nhl94_world_picker_current(char* home_league, int home_league_len, char* home,
                                           int home_len, char* away_league, int away_league_len,
                                           char* away, int away_len, char* rating_mode,
                                           int rating_mode_len) {
    const nhl94_world::MatchSelection selection = resolved_selection();
    copy_text(home_league, home_league_len, selection.home_league);
    copy_text(home, home_len, selection.home);
    copy_text(away_league, away_league_len, selection.away_league);
    copy_text(away, away_len, selection.away);
    copy_text(rating_mode, rating_mode_len, selection.rating_mode);
}

extern "C" int nhl94_world_apply_picked_match(const char* home_league, const char* home,
                                              const char* away_league, const char* away,
                                              const char* rating_mode, char* err, int err_len) {
    if (!home_league || !home || !away_league || !away || !rating_mode) {
        write_err(err, err_len, "picked match is incomplete");
        return 0;
    }
    if (!nhl94_world_apply_selection_arg("--home-league", home_league) ||
        !nhl94_world_apply_selection_arg("--home", home) ||
        !nhl94_world_apply_selection_arg("--away-league", away_league) ||
        !nhl94_world_apply_selection_arg("--away", away) ||
        !nhl94_world_apply_selection_arg("--rating-mode", rating_mode)) {
        write_err(err, err_len, "picked match could not be stored");
        return 0;
    }
    write_err(err, err_len, "");
    return 1;
}

extern "C" int nhl94_world_inject_selected(uint8_t* rom, size_t rom_size,
                                           uint32_t* home_block_addr, uint32_t* away_block_addr,
                                           int* home_players, int* away_players, char* err,
                                           int err_len) {
    const nhl94_world::MatchSelection selection = resolved_selection();

    const nhl94_world::MatchSetupResult setup =
        nhl94_world::inject_selected_match(rom, rom_size, selection);
    if (!setup.ok) {
        write_err(err, err_len, setup.error);
        return 0;
    }
    if (home_block_addr) {
        *home_block_addr = setup.home_block_addr;
    }
    if (away_block_addr) {
        *away_block_addr = setup.away_block_addr;
    }
    if (home_players) {
        *home_players = setup.home_players;
    }
    if (away_players) {
        *away_players = setup.away_players;
    }
    g_selection_summary = selection.home_league + " " + selection.home + " vs " +
                          selection.away_league + " " + selection.away + " (" +
                          selection.rating_mode + ")";
    write_err(err, err_len, "");
    return 1;
}

extern "C" const char* nhl94_world_selection_summary(void) {
    return g_selection_summary.c_str();
}
