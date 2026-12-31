#pragma once

#include "nhl94_world/match_setup.hpp"
#include "nhl94_world/types.hpp"

#include <string>

namespace nhl94_world {

// World Edition main-menu rows, top to bottom. Play Mode is the default row.
enum class MenuRow {
    PlayMode = 0,
    Players,
    Team1,
    Team2,
    RatingMode,
    PeriodLength,
    Goalies,
    UserRecords,
    Penalties,
    LineChanges,
    ClassicQuirks,
    StartGame,
    Count
};

// Verified on CRC32 9438F5DD by cycling the 1994 setup screen.
// Play Mode $017C8E / $FFD048: 0 Regular Season, 2 New Playoffs,
// 3 New Playoffs/7 game, 4 Shootout. Value 1 is Continue Playoffs and is
// not offered on a fresh setup screen.
inline constexpr int kPlayModeExhibition = 0;
// World Edition season mode. This value is not a 1994 setup word. A season
// game is written to the cartridge as Exhibition.
inline constexpr int kPlayModeSeason = 100;
inline constexpr int kPlayModeNewPlayoffs = 2;
inline constexpr int kPlayModeNewPlayoffs7 = 3;
inline constexpr int kPlayModeShootout = 4;

inline constexpr int kMenuRowCount = static_cast<int>(MenuRow::Count);

struct MainMenuState {
    MatchSelection match;
    int row = static_cast<int>(MenuRow::PlayMode);
};

int menu_row_count();
bool menu_row_is_team(int row);
const char* menu_row_label(int row);

// Move the highlight. Wraps.
void menu_move_row(MainMenuState& state, int delta);

// Left/Right on the highlighted row. Team rows step through clubs in the
// current league and wrap. Other rows cycle the 1994 option values.
bool menu_adjust(MainMenuState& state, const WorldDatabase& db, int delta, std::string& error);

// Team Menu result. Replaces that side's league and club.
bool menu_choose_club(MainMenuState& state, const WorldDatabase& db, bool home,
                      const std::string& league_id, const std::string& abbrev, std::string& error);

// "KHL · SKA Saint Petersburg" for a team row. Empty when the club is missing.
std::string menu_team_text(const MainMenuState& state, const WorldDatabase& db, bool home);

const char* menu_option_text(const MainMenuState& state, int row);

// Context hint. Team rows use "Enter: Team Menu" / "A: Team Menu".
std::string menu_hint(const MainMenuState& state, bool gamepad);

// Keep Players on a value the current Play Mode accepts.
void menu_clamp_players(MainMenuState& state);

bool menu_apply_option_arg(MatchSelection& selection, const char* key, const char* val);
const char* menu_play_mode_name(int value);
const char* menu_players_name(int play_mode, int value);
bool menu_parse_play_mode(const std::string& text, int& value);
bool menu_parse_players(int play_mode, const std::string& text, int& value);

}  // namespace nhl94_world
