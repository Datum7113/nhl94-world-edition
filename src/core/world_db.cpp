#include "nhl94_world/world_db.hpp"

#include "json.hpp"
#include "nhl94_world/rating_map.hpp"

#include <fstream>
#include <sstream>
#include <unordered_set>

namespace nhl94_world {
namespace {

bool read_utf8_file(const std::string& path, std::string& text) {
    std::ifstream in(path, std::ios::binary);
    if (!in) {
        return false;
    }
    std::ostringstream ss;
    ss << in.rdbuf();
    text = ss.str();
    if (text.size() >= 3 && static_cast<unsigned char>(text[0]) == 0xEF &&
        static_cast<unsigned char>(text[1]) == 0xBB &&
        static_cast<unsigned char>(text[2]) == 0xBF) {
        text.erase(0, 3);
    }
    return true;
}

std::string require_string(const json::Value& obj, const char* key, std::string& error) {
    const json::Value* v = obj.get(key);
    if (!v || !v->is_string() || v->string.empty()) {
        error = std::string("missing or empty string field '") + key + "'";
        return {};
    }
    return v->string;
}

bool require_number(const json::Value& obj, const char* key, double& out, std::string& error) {
    const json::Value* v = obj.get(key);
    if (!v || !v->is_number()) {
        error = std::string("missing numeric field '") + key + "'";
        return false;
    }
    out = v->number;
    return true;
}

bool parse_rgb(const json::Value& obj, const char* key, Rgb888& out, std::string& error) {
    const json::Value* v = obj.get(key);
    if (!v || !v->is_array() || v->array.size() != 3) {
        error = std::string("field '") + key + "' must be an [R,G,B] array";
        return false;
    }
    int channels[3] = {0, 0, 0};
    for (int i = 0; i < 3; ++i) {
        if (!v->array[static_cast<std::size_t>(i)].is_number()) {
            error = std::string("field '") + key + "' must contain numbers";
            return false;
        }
        channels[i] = static_cast<int>(v->array[static_cast<std::size_t>(i)].number);
        if (channels[i] < 0 || channels[i] > 255) {
            error = std::string("field '") + key + "' channel out of range 0..255";
            return false;
        }
    }
    out = Rgb888{static_cast<std::uint8_t>(channels[0]), static_cast<std::uint8_t>(channels[1]),
                 static_cast<std::uint8_t>(channels[2])};
    return true;
}

bool parse_optional_rgb(const json::Value& obj, const char* key, Rgb888& out, bool& present,
                        std::string& error) {
    present = false;
    if (!obj.get(key)) {
        return true;
    }
    if (!parse_rgb(obj, key, out, error)) {
        return false;
    }
    present = true;
    return true;
}

bool parse_ratings(const json::Value& obj, PlayerRatings& out, std::string& error) {
    auto read = [&](const char* key, std::uint8_t& dest, int max_value) -> bool {
        const json::Value* v = obj.get(key);
        if (!v) {
            return true;
        }
        if (!v->is_number()) {
            error = std::string("rating '") + key + "' must be a number";
            return false;
        }
        const int n = static_cast<int>(v->number);
        if (n < 0 || n > max_value) {
            error = std::string("rating '") + key + "' out of range";
            return false;
        }
        dest = static_cast<std::uint8_t>(n);
        return true;
    };
    return read("weight", out.weight, 15) && read("agility", out.agility, 6) &&
           read("speed", out.speed, 6) && read("offensive_awareness", out.offensive_awareness, 6) &&
           read("defensive_awareness", out.defensive_awareness, 6) &&
           read("shot_power", out.shot_power, 6) && read("shot_accuracy", out.shot_accuracy, 6) &&
           read("checking", out.checking, 6) && read("stick_handling", out.stick_handling, 6) &&
           read("passing", out.passing, 6) && read("endurance", out.endurance, 6) &&
           read("roughness", out.roughness, 6) && read("aggression", out.aggression, 6) &&
           read("goalie_glove_right", out.goalie_glove_right, 6) &&
           read("goalie_glove_left", out.goalie_glove_left, 6) &&
           read("goalie_stick_right", out.goalie_stick_right, 6) &&
           read("goalie_stick_left", out.goalie_stick_left, 6) &&
           read("goalie_puck_control", out.goalie_puck_control, 6);
}

bool parse_stats(const json::Value& obj, SeasonStats& out, std::string& error) {
    auto read_int = [&](const char* key, int& dest) -> bool {
        const json::Value* v = obj.get(key);
        if (!v) {
            return true;
        }
        if (!v->is_number()) {
            error = std::string("stats field '") + key + "' must be a number";
            return false;
        }
        dest = static_cast<int>(v->number);
        return true;
    };
    auto read_dbl = [&](const char* key, double& dest) -> bool {
        const json::Value* v = obj.get(key);
        if (!v) {
            return true;
        }
        if (!v->is_number()) {
            error = std::string("stats field '") + key + "' must be a number";
            return false;
        }
        dest = v->number;
        return true;
    };
    if (const json::Value* season = obj.get("season")) {
        if (!season->is_string()) {
            error = "stats.season must be a string";
            return false;
        }
        out.season = season->string;
    }
    return read_int("games_played", out.games_played) && read_int("goals", out.goals) &&
           read_int("assists", out.assists) && read_int("points", out.points) &&
           read_int("plus_minus", out.plus_minus) && read_int("pim", out.pim) &&
           read_int("shots", out.shots) && read_int("wins", out.wins) &&
           read_int("losses", out.losses) && read_int("shutouts", out.shutouts) &&
           read_dbl("gaa", out.gaa) && read_dbl("save_pct", out.save_pct);
}

bool parse_player(const json::Value& obj, const std::string& league_id, Player& out,
                  std::string& error) {
    if (!obj.is_object()) {
        error = "player entry must be an object";
        return false;
    }
    out.id = require_string(obj, "id", error);
    if (!error.empty()) {
        return false;
    }
    out.full_name = require_string(obj, "full_name", error);
    if (!error.empty()) {
        return false;
    }
    double jersey = 0;
    if (!require_number(obj, "jersey_number", jersey, error)) {
        return false;
    }
    out.jersey_number = static_cast<int>(jersey);
    const std::string position = require_string(obj, "position", error);
    if (!error.empty() || !parse_position(position, out.position)) {
        if (error.empty()) {
            error = "invalid position '" + position + "'";
        }
        return false;
    }
    const std::string handed = require_string(obj, "handedness", error);
    if (!error.empty() || !parse_handedness(handed, out.handedness)) {
        if (error.empty()) {
            error = "invalid handedness '" + handed + "'";
        }
        return false;
    }
    if (const json::Value* weight = obj.get("weight_lbs")) {
        if (!weight->is_number()) {
            error = "player.weight_lbs must be a number";
            return false;
        }
        out.weight_lbs = static_cast<int>(weight->number);
    }

    const json::Value* ratings = obj.get("ratings");
    const json::Value* stats = obj.get("stats");
    if (stats) {
        if (!stats->is_object()) {
            error = "player.stats must be an object";
            return false;
        }
        SeasonStats parsed;
        if (!parse_stats(*stats, parsed, error)) {
            return false;
        }
        out.stats = parsed;
    }
    if (ratings) {
        if (!ratings->is_object()) {
            error = "player.ratings must be an object";
            return false;
        }
        if (!parse_ratings(*ratings, out.ratings, error)) {
            return false;
        }
    } else if (out.stats) {
        out.ratings = map_stats_to_ratings(out, league_id, current_rating_scale_mode());
        out.ratings_from_stats = true;
    } else {
        error = "player '" + out.id + "' needs ratings or stats";
        return false;
    }
    return true;
}

bool parse_team(const json::Value& obj, const std::string& league_id, Team& out, std::string& error) {
    if (!obj.is_object()) {
        error = "team entry must be an object";
        return false;
    }
    out.id = require_string(obj, "id", error);
    if (!error.empty()) {
        return false;
    }
    out.league_id = league_id;
    if (const json::Value* explicit_league = obj.get("league_id")) {
        if (!explicit_league->is_string() || explicit_league->string != league_id) {
            error = "team '" + out.id + "' league_id does not match parent league";
            return false;
        }
    }
    out.city = require_string(obj, "city", error);
    if (!error.empty()) {
        return false;
    }
    out.name = require_string(obj, "name", error);
    if (!error.empty()) {
        return false;
    }
    out.abbrev = require_string(obj, "abbrev", error);
    if (!error.empty()) {
        return false;
    }
    if (const json::Value* arena = obj.get("arena")) {
        if (!arena->is_string()) {
            error = "team.arena must be a string";
            return false;
        }
        out.arena = arena->string;
    }
    if (!parse_rgb(obj, "home_color", out.home_color, error) ||
        !parse_rgb(obj, "away_color", out.away_color, error)) {
        return false;
    }
    if (!parse_optional_rgb(obj, "accent_color", out.accent_color, out.has_accent_color, error)) {
        return false;
    }
    bool has_pants = false;
    if (!parse_optional_rgb(obj, "pants_color", out.pants_color, has_pants, error)) {
        return false;
    }
    if (!has_pants) {
        out.pants_color = out.home_color;
    }
    out.has_pants_color = true;
    const json::Value* players = obj.get("players");
    if (!players || !players->is_array() || players->array.empty()) {
        error = "team '" + out.id + "' needs a non-empty players array";
        return false;
    }
    for (const json::Value& player_value : players->array) {
        Player player;
        if (!parse_player(player_value, league_id, player, error)) {
            error = "team '" + out.id + "': " + error;
            return false;
        }
        out.players.push_back(std::move(player));
    }
    return true;
}

bool parse_league(const json::Value& obj, League& out, std::string& error) {
    if (!obj.is_object()) {
        error = "league entry must be an object";
        return false;
    }
    out.id = require_string(obj, "id", error);
    if (!error.empty()) {
        return false;
    }
    out.name = require_string(obj, "name", error);
    if (!error.empty()) {
        return false;
    }
    out.short_name = require_string(obj, "short_name", error);
    if (!error.empty()) {
        return false;
    }
    out.country = require_string(obj, "country", error);
    if (!error.empty()) {
        return false;
    }
    if (const json::Value* pyramid = obj.get("pyramid_id")) {
        if (!pyramid->is_string()) {
            error = "league.pyramid_id must be a string";
            return false;
        }
        out.pyramid_id = pyramid->string;
    }
    double tier = 1;
    if (!require_number(obj, "tier", tier, error)) {
        return false;
    }
    out.tier = static_cast<int>(tier);
    if (const json::Value* promotes = obj.get("promotes_to")) {
        if (!promotes->is_string()) {
            error = "league.promotes_to must be a string";
            return false;
        }
        out.promotes_to = promotes->string;
    }
    if (const json::Value* relegates = obj.get("relegates_to")) {
        if (!relegates->is_string()) {
            error = "league.relegates_to must be a string";
            return false;
        }
        out.relegates_to = relegates->string;
    }
    const std::string rink = require_string(obj, "rink_standard", error);
    if (!error.empty() || !parse_rink_standard(rink, out.rink_standard)) {
        if (error.empty()) {
            error = "invalid rink_standard '" + rink + "'";
        }
        return false;
    }
    if (const json::Value* rules = obj.get("rules")) {
        if (!rules->is_object()) {
            error = "league.rules must be an object";
            return false;
        }
        if (const json::Value* notes = rules->get("notes")) {
            if (!notes->is_string()) {
                error = "league.rules.notes must be a string";
                return false;
            }
            out.rules.notes = notes->string;
        }
    }
    const json::Value* teams = obj.get("teams");
    if (!teams || !teams->is_array() || teams->array.empty()) {
        error = "league '" + out.id + "' needs a non-empty teams array";
        return false;
    }
    for (const json::Value& team_value : teams->array) {
        Team team;
        if (!parse_team(team_value, out.id, team, error)) {
            return false;
        }
        out.teams.push_back(std::move(team));
    }
    return true;
}

}  // namespace

std::string validate_world(const WorldDatabase& db) {
    if (db.leagues.empty()) {
        return "world database has no leagues";
    }
    std::unordered_set<std::string> league_ids;
    std::unordered_set<std::string> team_ids;
    std::unordered_set<std::string> player_ids;
    for (const League& league : db.leagues) {
        if (!league_ids.insert(league.id).second) {
            return "duplicate league id '" + league.id + "'";
        }
        if (league.tier < 1) {
            return "league '" + league.id + "' tier must be >= 1";
        }
        if (league.teams.empty()) {
            return "league '" + league.id + "' has no teams";
        }
    }
    for (const League& league : db.leagues) {
        // Neighbouring tiers may arrive in a later league file. If the named
        // league is already loaded, still enforce the pyramid direction.
        if (!league.promotes_to.empty()) {
            const League* above = db.find_league(league.promotes_to);
            if (above && above->tier >= league.tier) {
                return "league '" + league.id + "' promotes_to must be a higher tier";
            }
        }
        if (!league.relegates_to.empty()) {
            const League* below = db.find_league(league.relegates_to);
            if (below && below->tier <= league.tier) {
                return "league '" + league.id + "' relegates_to must be a lower tier";
            }
        }
        for (const Team& team : league.teams) {
            if (!team_ids.insert(team.id).second) {
                return "duplicate team id '" + team.id + "'";
            }
            if (team.league_id != league.id) {
                return "team '" + team.id + "' league_id mismatch";
            }
            if (team.abbrev.size() < 2 || team.abbrev.size() > 3) {
                return "team '" + team.id + "' abbrev must be 2 or 3 characters";
            }
            if (team.players.empty() || team.players.size() > 80) {
                return "team '" + team.id + "' roster size must be 1..80";
            }
            int goalies = 0;
            for (const Player& player : team.players) {
                if (!player_ids.insert(player.id).second) {
                    return "duplicate player id '" + player.id + "'";
                }
                if (player.jersey_number < 0 || player.jersey_number > 99) {
                    return "player '" + player.id + "' jersey_number must be 0..99";
                }
                if (player.full_name.empty()) {
                    return "player '" + player.id + "' name is empty";
                }
                if (is_goalie(player)) {
                    ++goalies;
                }
            }
            if (goalies < 1) {
                return "team '" + team.id + "' needs at least one goalie";
            }
        }
    }
    return {};
}

LoadResult load_world_json_text(const std::string& text, const std::string& origin,
                                RatingScaleMode mode) {
    const RatingScaleMode previous = current_rating_scale_mode();
    set_rating_scale_mode(mode);
    LoadResult result = load_world_json_text(text, origin);
    set_rating_scale_mode(previous);
    if (result.ok) {
        apply_rating_scale(result.db, mode);
    }
    return result;
}

LoadResult load_world_json_text(const std::string& text, const std::string& origin) {
    LoadResult result;
    json::Value root;
    try {
        root = json::parse(text);
    } catch (const json::ParseError& ex) {
        result.error = origin + ": JSON parse error: " + ex.what();
        return result;
    }
    if (!root.is_object()) {
        result.error = origin + ": root must be an object";
        return result;
    }
    if (const json::Value* season = root.get("season")) {
        if (!season->is_string()) {
            result.error = origin + ": season must be a string";
            return result;
        }
        result.db.season = season->string;
    }
    const json::Value* leagues = root.get("leagues");
    if (!leagues || !leagues->is_array() || leagues->array.empty()) {
        result.error = origin + ": leagues must be a non-empty array";
        return result;
    }
    std::string error;
    for (const json::Value& league_value : leagues->array) {
        League league;
        if (!parse_league(league_value, league, error)) {
            result.error = origin + ": " + error;
            return result;
        }
        result.db.leagues.push_back(std::move(league));
    }
    error = validate_world(result.db);
    if (!error.empty()) {
        result.error = origin + ": " + error;
        return result;
    }
    result.ok = true;
    return result;
}

LoadResult load_world_json_file(const std::string& path) {
    LoadResult result;
    std::string text;
    if (!read_utf8_file(path, text)) {
        result.error = "could not open " + path;
        return result;
    }
    return load_world_json_text(text, path);
}

LoadResult load_league_directory(const std::string& directory, RatingScaleMode mode) {
    static const char* kLeagueFiles[] = {
        "nhl_2025_26.json",   "khl_2025_26.json",  "shl_2025_26.json", "nl_2025_26.json",
        "liiga_2025_26.json", "del_2025_26.json",  "extraliga_2025_26.json",
    };
    LoadResult merged;
    merged.db.season = "2025-2026";
    for (const char* file : kLeagueFiles) {
        const std::string path = directory + "/" + file;
        LoadResult one = load_world_json_file(path, mode);
        if (!one.ok) {
            merged.error = one.error;
            return merged;
        }
        if (merged.db.leagues.empty()) {
            merged.db.season = one.db.season;
        }
        for (League& league : one.db.leagues) {
            merged.db.leagues.push_back(std::move(league));
        }
    }
    const std::string error = validate_world(merged.db);
    if (!error.empty()) {
        merged.error = directory + ": " + error;
        return merged;
    }
    merged.ok = true;
    return merged;
}

LoadResult load_world_json_file(const std::string& path, RatingScaleMode mode) {
    LoadResult result;
    std::string text;
    if (!read_utf8_file(path, text)) {
        result.error = "could not open " + path;
        return result;
    }
    return load_world_json_text(text, path, mode);
}

}  // namespace nhl94_world
