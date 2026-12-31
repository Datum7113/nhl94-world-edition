#include "nhl94_world/main_menu.hpp"

#include <cctype>
#include <string>
#include <vector>

namespace nhl94_world {
namespace {

std::string lower_ascii(std::string text) {
    for (char& ch : text) {
        ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
    }
    return text;
}

std::string upper_ascii(std::string text) {
    for (char& ch : text) {
        ch = static_cast<char>(std::toupper(static_cast<unsigned char>(ch)));
    }
    return text;
}

const int kPlayModes[] = {kPlayModeExhibition, kPlayModeSeason, kPlayModeNewPlayoffs,
                          kPlayModeNewPlayoffs7, kPlayModeShootout};
const int kExhibitionPlayers[] = {1, 2, 3, 4, 0};
const int kPlayoffPlayers[] = {7, 5, 6};
const int kShootoutPlayers[] = {0, 1, 2, 4};
const int kPeriods[] = {1, 2, 0};
const int kGoalies[] = {0, 1};
const int kRecords[] = {1, 0};
const int kPenalties[] = {0, 1, 2};
const int kLines[] = {1, 2, 0};

template <std::size_t N>
int cycle_value(int current, const int (&values)[N], int delta) {
    int index = 0;
    for (std::size_t i = 0; i < N; ++i) {
        if (values[i] == current) {
            index = static_cast<int>(i);
            break;
        }
    }
    const int count = static_cast<int>(N);
    index = (index + delta) % count;
    if (index < 0) {
        index += count;
    }
    return values[index];
}

const int* player_values(int play_mode, int& count) {
    if (play_mode == kPlayModeNewPlayoffs || play_mode == kPlayModeNewPlayoffs7) {
        count = 3;
        return kPlayoffPlayers;
    }
    if (play_mode == kPlayModeShootout) {
        count = 4;
        return kShootoutPlayers;
    }
    count = 5;
    return kExhibitionPlayers;
}

bool player_allowed(int play_mode, int value) {
    int count = 0;
    const int* values = player_values(play_mode, count);
    for (int i = 0; i < count; ++i) {
        if (values[i] == value) {
            return true;
        }
    }
    return false;
}

int default_players(int play_mode) {
    if (play_mode == kPlayModeNewPlayoffs || play_mode == kPlayModeNewPlayoffs7) {
        return 7;
    }
    if (play_mode == kPlayModeShootout) {
        return 0;
    }
    return 1;
}

int find_league_index(const WorldDatabase& db, const std::string& league_id) {
    const std::string want = lower_ascii(league_id);
    for (std::size_t i = 0; i < db.leagues.size(); ++i) {
        if (lower_ascii(db.leagues[i].id) == want) {
            return static_cast<int>(i);
        }
    }
    return -1;
}

int find_club_index(const League& league, const std::string& abbrev) {
    const std::string want = upper_ascii(abbrev);
    for (std::size_t i = 0; i < league.teams.size(); ++i) {
        if (upper_ascii(league.teams[i].abbrev) == want) {
            return static_cast<int>(i);
        }
    }
    return -1;
}

bool cycle_club(MatchSelection& match, const WorldDatabase& db, bool home, int delta,
                std::string& error) {
    std::string& league_id = home ? match.home_league : match.away_league;
    std::string& abbrev = home ? match.home : match.away;
    const int league_index = find_league_index(db, league_id);
    if (league_index < 0) {
        error = "league '" + league_id + "' is not in the Core 7 directory";
        return false;
    }
    const League& league = db.leagues[static_cast<std::size_t>(league_index)];
    if (league.teams.empty()) {
        error = "league '" + league_id + "' has no clubs";
        return false;
    }
    int club = find_club_index(league, abbrev);
    if (club < 0) {
        club = 0;
    }
    const int count = static_cast<int>(league.teams.size());
    club = (club + delta) % count;
    if (club < 0) {
        club += count;
    }
    abbrev = league.teams[static_cast<std::size_t>(club)].abbrev;
    error.clear();
    return true;
}

}  // namespace

int menu_row_count() {
    return kMenuRowCount;
}

bool menu_row_is_team(int row) {
    return row == static_cast<int>(MenuRow::Team1) || row == static_cast<int>(MenuRow::Team2);
}

const char* menu_row_label(int row) {
    switch (static_cast<MenuRow>(row)) {
        case MenuRow::PlayMode:
            return "Play Mode";
        case MenuRow::Players:
            return "Players";
        case MenuRow::Team1:
            return "Team 1 (Home)";
        case MenuRow::Team2:
            return "Team 2 (Away)";
        case MenuRow::RatingMode:
            return "Rating Mode";
        case MenuRow::PeriodLength:
            return "Per. Length";
        case MenuRow::Goalies:
            return "Goalies";
        case MenuRow::UserRecords:
            return "User Records";
        case MenuRow::Penalties:
            return "Penalties";
        case MenuRow::LineChanges:
            return "Line Changes";
        case MenuRow::ClassicQuirks:
            return "Classic Quirks";
        case MenuRow::StartGame:
            return "Start Game";
        case MenuRow::Count:
            break;
    }
    return "";
}

void menu_move_row(MainMenuState& state, int delta) {
    const int count = menu_row_count();
    int row = (state.row + delta) % count;
    if (row < 0) {
        row += count;
    }
    state.row = row;
}

void menu_clamp_players(MainMenuState& state) {
    if (!player_allowed(state.match.play_mode, state.match.players)) {
        state.match.players = default_players(state.match.play_mode);
    }
}

bool menu_adjust(MainMenuState& state, const WorldDatabase& db, int delta, std::string& error) {
    error.clear();
    if (delta == 0) {
        return true;
    }
    const int step = delta > 0 ? 1 : -1;
    switch (static_cast<MenuRow>(state.row)) {
        case MenuRow::PlayMode:
            state.match.play_mode = cycle_value(state.match.play_mode, kPlayModes, step);
            menu_clamp_players(state);
            return true;
        case MenuRow::Players: {
            int count = 0;
            const int* values = player_values(state.match.play_mode, count);
            int index = 0;
            for (int i = 0; i < count; ++i) {
                if (values[i] == state.match.players) {
                    index = i;
                    break;
                }
            }
            index = (index + step) % count;
            if (index < 0) {
                index += count;
            }
            state.match.players = values[index];
            return true;
        }
        case MenuRow::Team1:
            return cycle_club(state.match, db, true, step, error);
        case MenuRow::Team2:
            return cycle_club(state.match, db, false, step, error);
        case MenuRow::RatingMode:
            state.match.rating_mode = state.match.rating_mode == "arcade" ? "world" : "arcade";
            return true;
        case MenuRow::PeriodLength:
            state.match.period_length = cycle_value(state.match.period_length, kPeriods, step);
            return true;
        case MenuRow::Goalies:
            state.match.goalies = cycle_value(state.match.goalies, kGoalies, step);
            return true;
        case MenuRow::UserRecords:
            state.match.user_records = cycle_value(state.match.user_records, kRecords, step);
            return true;
        case MenuRow::Penalties:
            state.match.penalties = cycle_value(state.match.penalties, kPenalties, step);
            return true;
        case MenuRow::LineChanges:
            state.match.line_changes = cycle_value(state.match.line_changes, kLines, step);
            return true;
        case MenuRow::ClassicQuirks:
            state.match.classic_quirks = state.match.classic_quirks ? 0 : 1;
            return true;
        case MenuRow::StartGame:
        case MenuRow::Count:
            return true;
    }
    return true;
}

bool menu_choose_club(MainMenuState& state, const WorldDatabase& db, bool home,
                      const std::string& league_id, const std::string& abbrev, std::string& error) {
    const Team* team = find_league_team(db, league_id, abbrev);
    if (!team) {
        error = "club '" + abbrev + "' was not found in league '" + league_id + "'";
        return false;
    }
    if (home) {
        state.match.home_league = lower_ascii(league_id);
        state.match.home = team->abbrev;
    } else {
        state.match.away_league = lower_ascii(league_id);
        state.match.away = team->abbrev;
    }
    error.clear();
    return true;
}

std::string menu_team_text(const MainMenuState& state, const WorldDatabase& db, bool home) {
    const std::string& league_id = home ? state.match.home_league : state.match.away_league;
    const std::string& abbrev = home ? state.match.home : state.match.away;
    const League* league = db.find_league(lower_ascii(league_id));
    const Team* team = find_league_team(db, league_id, abbrev);
    if (!league || !team) {
        return upper_ascii(league_id) + " · " + abbrev;
    }
    const std::string tag = league->short_name.empty() ? upper_ascii(league->id) : league->short_name;
    return tag + " · " + team->name;
}

const char* menu_play_mode_name(int value) {
    switch (value) {
        case kPlayModeExhibition:
            return "Exhibition";
        case kPlayModeSeason:
            return "Season";
        case kPlayModeNewPlayoffs:
            return "New Playoffs";
        case kPlayModeNewPlayoffs7:
            return "New Playoffs/7 game";
        case kPlayModeShootout:
            return "Shootout";
        default:
            return "Exhibition";
    }
}

const char* menu_players_name(int play_mode, int value) {
    if (play_mode == kPlayModeNewPlayoffs || play_mode == kPlayModeNewPlayoffs7) {
        switch (value) {
            case 7:
                return "One";
            case 5:
                return "Two - Head to Head";
            case 6:
                return "Two - Teammates";
            default:
                return "One";
        }
    }
    switch (value) {
        case 0:
            return "Demo";
        case 1:
            return "One - Home";
        case 2:
            return "One - Visitor";
        case 3:
            return "Two - Teammates";
        case 4:
            return "Two - Head to Head";
        default:
            return "One - Home";
    }
}

const char* menu_option_text(const MainMenuState& state, int row) {
    switch (static_cast<MenuRow>(row)) {
        case MenuRow::PlayMode:
            return menu_play_mode_name(state.match.play_mode);
        case MenuRow::Players:
            return menu_players_name(state.match.play_mode, state.match.players);
        case MenuRow::RatingMode:
            return state.match.rating_mode == "arcade" ? "Arcade" : "World";
        case MenuRow::PeriodLength:
            if (state.match.period_length == 0) {
                return "5 Minutes";
            }
            if (state.match.period_length == 2) {
                return "20 Minutes";
            }
            return "10 Minutes";
        case MenuRow::Goalies:
            return state.match.goalies == 1 ? "Auto Control" : "Manual Control";
        case MenuRow::UserRecords:
            return state.match.user_records == 0 ? "On" : "Off";
        case MenuRow::Penalties:
            if (state.match.penalties == 1) {
                return "On";
            }
            if (state.match.penalties == 2) {
                return "On Except Off-sides";
            }
            return "Off";
        case MenuRow::LineChanges:
            if (state.match.line_changes == 0) {
                return "On";
            }
            if (state.match.line_changes == 2) {
                return "Auto";
            }
            return "Off";
        case MenuRow::ClassicQuirks:
            return state.match.classic_quirks ? "On" : "Off";
        case MenuRow::Team1:
        case MenuRow::Team2:
        case MenuRow::StartGame:
        case MenuRow::Count:
            break;
    }
    return "";
}

std::string menu_hint(const MainMenuState& state, bool gamepad) {
    if (menu_row_is_team(state.row)) {
        if (gamepad) {
            return "◀▶ Change team   A: Team Menu";
        }
        return "◀▶ Change team   Enter: Team Menu";
    }
    if (state.row == static_cast<int>(MenuRow::StartGame)) {
        return gamepad ? "A Start Game   B Back" : "Enter Start Game   Esc Back";
    }
    if (gamepad) {
        return "Up/Down Move   Left/Right Change option   A Select   B Back";
    }
    return "Up/Down Move   Left/Right Change option   Enter Select   Esc Back";
}

std::string option_key(std::string text) {
    text = lower_ascii(text);
    std::string key;
    for (char ch : text) {
        if (ch == ' ' || ch == '/' || ch == '_' || ch == '-') {
            if (!key.empty() && key.back() != '-') {
                key.push_back('-');
            }
            continue;
        }
        key.push_back(ch);
    }
    if (!key.empty() && key.back() == '-') {
        key.pop_back();
    }
    return key;
}

bool menu_parse_play_mode(const std::string& text, int& value) {
    const std::string key = option_key(text);
    if (key == "exhibition" || key == "regular" || key == "regular-season" || key == "0") {
        value = kPlayModeExhibition;
        return true;
    }
    if (key == "season") {
        value = kPlayModeSeason;
        return true;
    }
    if (key == "new-playoffs" || key == "playoffs" || key == "2") {
        value = kPlayModeNewPlayoffs;
        return true;
    }
    if (key == "new-playoffs-7" || key == "new-playoffs-7-game" || key == "playoffs-7" ||
        key == "3") {
        value = kPlayModeNewPlayoffs7;
        return true;
    }
    if (key == "shootout" || key == "4") {
        value = kPlayModeShootout;
        return true;
    }
    return false;
}

bool menu_parse_players(int play_mode, const std::string& text, int& value) {
    const std::string key = option_key(text);
    const bool playoffs =
        play_mode == kPlayModeNewPlayoffs || play_mode == kPlayModeNewPlayoffs7;
    int parsed = -1;
    if (key == "demo" || key == "0") {
        parsed = 0;
    } else if (key == "one-home" || key == "1") {
        parsed = playoffs ? 7 : 1;
    } else if (key == "one-visitor" || key == "2") {
        parsed = 2;
    } else if (key == "two-teammates" || key == "3" || key == "playoff-teammates" || key == "6") {
        parsed = playoffs ? 6 : 3;
    } else if (key == "two-head-to-head" || key == "4" || key == "playoff-head-to-head" ||
               key == "5") {
        parsed = playoffs ? 5 : 4;
    } else if (key == "one" || key == "7") {
        parsed = playoffs ? 7 : 1;
    }
    if (parsed < 0 || !player_allowed(play_mode, parsed)) {
        return false;
    }
    value = parsed;
    return true;
}

bool menu_apply_option_arg(MatchSelection& selection, const char* key, const char* val) {
    if (!key || !val) {
        return false;
    }
    const std::string flag = key;
    const std::string text = val;
    if (flag == "--play-mode" || flag == "play_mode") {
        return menu_parse_play_mode(text, selection.play_mode);
    }
    if (flag == "--players" || flag == "players") {
        return menu_parse_players(selection.play_mode, text, selection.players);
    }
    if (flag == "--period-length" || flag == "period_length") {
        const std::string key_text = lower_ascii(text);
        if (key_text == "5" || key_text == "5-minutes") {
            selection.period_length = 0;
            return true;
        }
        if (key_text == "10" || key_text == "10-minutes") {
            selection.period_length = 1;
            return true;
        }
        if (key_text == "20" || key_text == "20-minutes") {
            selection.period_length = 2;
            return true;
        }
        return false;
    }
    if (flag == "--goalies" || flag == "goalies") {
        const std::string key_text = lower_ascii(text);
        if (key_text == "manual" || key_text == "0") {
            selection.goalies = 0;
            return true;
        }
        if (key_text == "auto" || key_text == "1") {
            selection.goalies = 1;
            return true;
        }
        return false;
    }
    if (flag == "--user-records" || flag == "user_records") {
        const std::string key_text = lower_ascii(text);
        if (key_text == "on" || key_text == "0") {
            selection.user_records = 0;
            return true;
        }
        if (key_text == "off" || key_text == "1") {
            selection.user_records = 1;
            return true;
        }
        return false;
    }
    if (flag == "--penalties" || flag == "penalties") {
        const std::string key_text = lower_ascii(text);
        if (key_text == "off" || key_text == "0") {
            selection.penalties = 0;
            return true;
        }
        if (key_text == "on" || key_text == "1") {
            selection.penalties = 1;
            return true;
        }
        if (key_text == "except-offsides" || key_text == "on-except-offsides" || key_text == "2") {
            selection.penalties = 2;
            return true;
        }
        return false;
    }
    if (flag == "--line-changes" || flag == "line_changes") {
        const std::string key_text = lower_ascii(text);
        if (key_text == "on" || key_text == "0") {
            selection.line_changes = 0;
            return true;
        }
        if (key_text == "off" || key_text == "1") {
            selection.line_changes = 1;
            return true;
        }
        if (key_text == "auto" || key_text == "2") {
            selection.line_changes = 2;
            return true;
        }
        return false;
    }
    if (flag == "--classic-quirks" || flag == "classic_quirks") {
        const std::string key_text = lower_ascii(text);
        if (key_text.empty() || key_text == "on" || key_text == "1") {
            selection.classic_quirks = 1;
            return true;
        }
        if (key_text == "off" || key_text == "0") {
            selection.classic_quirks = 0;
            return true;
        }
        return false;
    }
    return false;
}

}  // namespace nhl94_world
