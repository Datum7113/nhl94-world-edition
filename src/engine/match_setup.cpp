#include "nhl94_world/match_setup.hpp"

#include "nhl94_world/main_menu.hpp"
#include "nhl94_world/nhl94_rom.hpp"
#include "nhl94_world/world_db.hpp"

#include <cctype>
#include <fstream>
#include <sstream>
#include <utility>
#include <vector>

namespace nhl94_world {
namespace {

std::string trim(const std::string& text) {
    std::size_t begin = 0;
    while (begin < text.size() && std::isspace(static_cast<unsigned char>(text[begin]))) {
        ++begin;
    }
    std::size_t end = text.size();
    while (end > begin && std::isspace(static_cast<unsigned char>(text[end - 1]))) {
        --end;
    }
    return text.substr(begin, end - begin);
}

std::string upper_ascii(std::string text) {
    for (char& ch : text) {
        ch = static_cast<char>(std::toupper(static_cast<unsigned char>(ch)));
    }
    return text;
}

std::string lower_ascii(std::string text) {
    for (char& ch : text) {
        ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
    }
    return text;
}

bool set_slot(const std::string& text, int& slot, std::string& error) {
    try {
        const int value = std::stoi(text);
        if (value < 0 || value >= kNhl94TeamSlots) {
            error = "team slot must be in 0..27";
            return false;
        }
        slot = value;
        return true;
    } catch (...) {
        error = "team slot must be an integer in 0..27";
        return false;
    }
}

}  // namespace

RatingScaleMode rating_mode_from_name(const std::string& name, bool& ok) {
    const std::string key = lower_ascii(trim(name));
    ok = true;
    if (key == "world" || key == "worldabsolute" || key == "world-absolute") {
        return RatingScaleMode::WorldAbsolute;
    }
    if (key == "arcade" || key == "league" || key == "leaguerelative" ||
        key == "league-relative") {
        return RatingScaleMode::LeagueRelative;
    }
    ok = false;
    return RatingScaleMode::WorldAbsolute;
}

bool apply_match_arg(MatchSelection& selection, const char* key, const char* val) {
    if (!key || !val) {
        return false;
    }
    const std::string flag = key;
    if (flag == "--home-league") {
        selection.home_league = lower_ascii(val);
        return true;
    }
    if (flag == "--home") {
        selection.home = val;
        return true;
    }
    if (flag == "--away-league") {
        selection.away_league = lower_ascii(val);
        return true;
    }
    if (flag == "--away") {
        selection.away = val;
        return true;
    }
    if (flag == "--rating-mode") {
        selection.rating_mode = lower_ascii(val);
        return true;
    }
    if (flag == "--data-dir") {
        selection.data_dir = val;
        return true;
    }
    std::string error;
    if (flag == "--home-slot") {
        return set_slot(val, selection.home_slot, error);
    }
    if (flag == "--away-slot") {
        return set_slot(val, selection.away_slot, error);
    }
    if (flag == "--world-off") {
        selection.enabled = false;
        return true;
    }
    if (menu_apply_option_arg(selection, key, val)) {
        return true;
    }
    if (flag == "--world-edition") {
        const std::string mode = lower_ascii(trim(val));
        if (mode.empty() || mode == "on" || mode == "1" || mode == "true") {
            selection.enabled = true;
            return true;
        }
        if (mode == "off" || mode == "0" || mode == "false") {
            selection.enabled = false;
            return true;
        }
        return false;
    }
    return false;
}

bool load_match_ini(const std::string& path, MatchSelection& selection, std::string& error) {
    std::ifstream in(path);
    if (!in) {
        error = "could not open " + path;
        return false;
    }
    std::string line;
    int line_no = 0;
    std::vector<std::pair<std::string, std::string>> option_lines;
    while (std::getline(in, line)) {
        ++line_no;
        const std::string trimmed = trim(line);
        if (trimmed.empty() || trimmed[0] == '#' || trimmed[0] == ';') {
            continue;
        }
        const std::size_t eq = trimmed.find('=');
        if (eq == std::string::npos) {
            error = path + ":" + std::to_string(line_no) + ": expected key=value";
            return false;
        }
        const std::string key = lower_ascii(trim(trimmed.substr(0, eq)));
        const std::string val = trim(trimmed.substr(eq + 1));
        if (key == "play_mode" || key == "players" || key == "period_length" || key == "goalies" ||
            key == "user_records" || key == "penalties" || key == "line_changes" ||
            key == "classic_quirks") {
            option_lines.emplace_back(key, val);
            continue;
        }
        std::string flag;
        if (key == "home_league") {
            flag = "--home-league";
        } else if (key == "home") {
            flag = "--home";
        } else if (key == "away_league") {
            flag = "--away-league";
        } else if (key == "away") {
            flag = "--away";
        } else if (key == "rating_mode") {
            flag = "--rating-mode";
        } else if (key == "data_dir") {
            flag = "--data-dir";
        } else if (key == "home_slot") {
            flag = "--home-slot";
        } else if (key == "away_slot") {
            flag = "--away-slot";
        } else if (key == "world_edition") {
            flag = "--world-edition";
        } else {
            error = path + ":" + std::to_string(line_no) + ": unknown key '" + key + "'";
            return false;
        }
        if (!apply_match_arg(selection, flag.c_str(), val.c_str())) {
            error = path + ":" + std::to_string(line_no) + ": invalid value for " + key;
            return false;
        }
    }
    // Play Mode decides which Players values are legal, so apply it first.
    for (const auto& item : option_lines) {
        if (item.first == "play_mode" && !apply_match_arg(selection, "play_mode", item.second.c_str())) {
            error = path + ": invalid value for play_mode";
            return false;
        }
    }
    for (const auto& item : option_lines) {
        if (item.first == "play_mode") {
            continue;
        }
        if (!apply_match_arg(selection, item.first.c_str(), item.second.c_str())) {
            error = path + ": invalid value for " + item.first;
            return false;
        }
    }
    error.clear();
    return true;
}

bool save_match_ini(const std::string& path, const MatchSelection& selection, std::string& error) {
    std::ofstream out(path);
    if (!out) {
        error = "could not write " + path;
        return false;
    }
    out << "# NHL '94 World Edition. The main menu writes the last picks here.\n";
    out << "# CLI flags override these values.\n";
    out << "world_edition=" << (selection.enabled ? "on" : "off") << "\n";
    out << "home_league=" << selection.home_league << "\n";
    out << "home=" << selection.home << "\n";
    out << "away_league=" << selection.away_league << "\n";
    out << "away=" << selection.away << "\n";
    out << "rating_mode=" << selection.rating_mode << "\n";
    out << "data_dir=" << selection.data_dir << "\n";
    out << "home_slot=" << selection.home_slot << "\n";
    out << "away_slot=" << selection.away_slot << "\n";
    out << "play_mode=" << menu_play_mode_name(selection.play_mode) << "\n";
    out << "players=" << menu_players_name(selection.play_mode, selection.players) << "\n";
    const char* period = "10";
    if (selection.period_length == 0) {
        period = "5";
    } else if (selection.period_length == 2) {
        period = "20";
    }
    out << "period_length=" << period << "\n";
    out << "goalies=" << (selection.goalies == 1 ? "auto" : "manual") << "\n";
    out << "user_records=" << (selection.user_records == 0 ? "on" : "off") << "\n";
    const char* penalties = "off";
    if (selection.penalties == 1) {
        penalties = "on";
    } else if (selection.penalties == 2) {
        penalties = "except-offsides";
    }
    out << "penalties=" << penalties << "\n";
    const char* lines = "off";
    if (selection.line_changes == 0) {
        lines = "on";
    } else if (selection.line_changes == 2) {
        lines = "auto";
    }
    out << "line_changes=" << lines << "\n";
    out << "classic_quirks=" << (selection.classic_quirks ? "on" : "off") << "\n";
    if (!out) {
        error = "could not write " + path;
        return false;
    }
    error.clear();
    return true;
}

const Team* find_league_team(const WorldDatabase& db, const std::string& league_id,
                             const std::string& abbrev_or_id) {
    const League* league = db.find_league(lower_ascii(league_id));
    if (!league) {
        return nullptr;
    }
    const std::string want = upper_ascii(abbrev_or_id);
    for (const Team& team : league->teams) {
        if (upper_ascii(team.abbrev) == want || lower_ascii(team.id) == lower_ascii(abbrev_or_id)) {
            return &team;
        }
    }
    return nullptr;
}

std::string describe_league_abbrevs(const WorldDatabase& db, const std::string& league_id) {
    const League* league = db.find_league(lower_ascii(league_id));
    if (!league) {
        std::ostringstream out;
        out << "unknown league '" << league_id << "'. Valid leagues:";
        for (const League& item : db.leagues) {
            out << ' ' << item.id;
        }
        return out.str();
    }
    std::ostringstream out;
    out << "valid " << league->id << " abbreviations:";
    for (const Team& team : league->teams) {
        out << ' ' << team.abbrev;
    }
    return out.str();
}

MatchSetupResult inject_selected_match(std::uint8_t* rom, std::size_t rom_size,
                                       const MatchSelection& selection) {
    MatchSetupResult result;
    bool mode_ok = false;
    const RatingScaleMode mode = rating_mode_from_name(selection.rating_mode, mode_ok);
    if (!mode_ok) {
        result.error = "rating mode must be world or arcade";
        return result;
    }
    const LoadResult loaded = load_league_directory(selection.data_dir, mode);
    if (!loaded.ok) {
        result.error = loaded.error;
        return result;
    }
    const Team* home = find_league_team(loaded.db, selection.home_league, selection.home);
    if (!home) {
        result.error = "home club '" + selection.home + "' was not found in league '" +
                       selection.home_league + "'. " +
                       describe_league_abbrevs(loaded.db, selection.home_league);
        return result;
    }
    const Team* away = find_league_team(loaded.db, selection.away_league, selection.away);
    if (!away) {
        result.error = "away club '" + selection.away + "' was not found in league '" +
                       selection.away_league + "'. " +
                       describe_league_abbrevs(loaded.db, selection.away_league);
        return result;
    }
    const std::uint32_t checksum_before = nhl94_game_checksum(rom, rom_size);

    // Full 26-man Core 7 blocks are larger than the original 1994 slots and,
    // together, larger than the 1264-byte FF tail. A 1 MB buffer therefore
    // keeps the largest roster that fits those verified regions. A buffer that
    // includes the runtime map past $100000 keeps the full 26-man subset.
    // A caller-supplied scratch offset (tests use $080000 on the synthetic
    // image) also keeps the full subset.
    Team home_match = *home;
    Team away_match = *away;
    home_match.players = select_match_roster(*home);
    away_match.players = select_match_roster(*away);

    auto try_inject = [&]() {
        return inject_match_teams(rom, rom_size, home_match, away_match, selection.home_slot,
                                  selection.away_slot, selection.scratch_offset);
    };
    InjectResult injected = try_inject();
    if (!injected.ok && selection.scratch_offset == 0) {
        while (!injected.ok &&
               (home_match.players.size() > 6 || away_match.players.size() > 6)) {
            const std::size_t home_bytes = encode_team_block(home_match).bytes.size();
            const std::size_t away_bytes = encode_team_block(away_match).bytes.size();
            if (home_match.players.size() > 6 &&
                (home_bytes >= away_bytes || away_match.players.size() <= 6)) {
                home_match.players.pop_back();
            } else if (away_match.players.size() > 6) {
                away_match.players.pop_back();
            } else {
                break;
            }
            injected = try_inject();
        }
    }
    if (!injected.ok) {
        result.error = injected.error;
        return result;
    }
    std::string checksum_error;
    if (!apply_team_select_defaults(rom, rom_size, selection.home_slot, selection.away_slot,
                                    checksum_error)) {
        result.error = checksum_error;
        return result;
    }
    if (!apply_menu_option_defaults(rom, rom_size, selection.play_mode, selection.players,
                                    selection.period_length, selection.goalies,
                                    selection.user_records, selection.penalties,
                                    selection.line_changes, checksum_error)) {
        result.error = checksum_error;
        return result;
    }
    // Calc_Checksum runs from the recompiled immediate, and it reads g_rom.
    // Restore the pre-injection longword sum so the boot check still passes.
    // Do this before the Genesis header refresh: the pad at $01AD98 is inside
    // the header checksum range, while $018E itself is skipped by Calc_Checksum.
    if (!repair_nhl94_game_checksum(rom, rom_size, checksum_before, checksum_error)) {
        result.error = checksum_error;
        return result;
    }
    if (!refresh_rom_header_checksum(rom, rom_size, checksum_error)) {
        result.error = checksum_error;
        return result;
    }
    result.ok = true;
    result.home_id = home->id;
    result.away_id = away->id;
    result.home_block_addr = injected.home_block_addr;
    result.away_block_addr = injected.away_block_addr;
    result.home_block_size = static_cast<std::uint32_t>(encode_team_block(home_match).bytes.size());
    result.away_block_size = static_cast<std::uint32_t>(encode_team_block(away_match).bytes.size());
    result.home_players = static_cast<int>(home_match.players.size());
    result.away_players = static_cast<int>(away_match.players.size());
    return result;
}

}  // namespace nhl94_world
