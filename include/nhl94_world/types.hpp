#pragma once

#include "nhl94_world/genesis_color.hpp"

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace nhl94_world {

enum class RinkStandard {
    Nhl,
    Hybrid,
    Iihf,
};

enum class Position {
    C,
    LW,
    RW,
    LD,
    RD,
    G,
};

enum class Handedness {
    Left,
    Right,
};

// NHL '94 ratings. Ability ratings are 0..6. Weight is the 0..15 class where
// pounds = 140 + weight_class * 8. Goalies reuse several fields with the
// meanings documented in NHL94Recomp/docs/STRUCTURES.md and nhl94.com.
struct PlayerRatings {
    std::uint8_t weight = 4;                 // 0..15 class
    std::uint8_t agility = 3;
    std::uint8_t speed = 3;
    std::uint8_t offensive_awareness = 3;
    std::uint8_t defensive_awareness = 3;
    std::uint8_t shot_power = 3;             // goalies: puck control
    std::uint8_t shot_accuracy = 3;          // 0 or 1 marks a goalie in ROM
    std::uint8_t checking = 3;
    std::uint8_t stick_handling = 3;         // goalies: unused / 0
    std::uint8_t passing = 3;                // goalies: glove right
    std::uint8_t endurance = 3;              // goalies: stick right
    std::uint8_t roughness = 3;              // penalty-shot bias nibble; goalies: stick left
    std::uint8_t aggression = 3;             // goalies: glove left
    std::uint8_t goalie_glove_right = 0;
    std::uint8_t goalie_glove_left = 0;
    std::uint8_t goalie_stick_right = 0;
    std::uint8_t goalie_stick_left = 0;
    std::uint8_t goalie_puck_control = 0;
};

// Optional 2025-2026 counting stats. Used by the deterministic mapper stub
// when explicit NHL '94 ratings are omitted.
struct SeasonStats {
    std::string season = "2025-2026";
    int games_played = 0;
    int goals = 0;
    int assists = 0;
    int points = 0;
    int plus_minus = 0;
    int pim = 0;
    int shots = 0;
    int wins = 0;
    int losses = 0;
    int shutouts = 0;
    double gaa = 0.0;
    double save_pct = 0.0;
};

struct Player {
    std::string id;
    std::string full_name;
    int jersey_number = 0;  // 0..99, stored as BCD in the ROM
    Position position = Position::C;
    Handedness handedness = Handedness::Left;
    int weight_lbs = 0;  // 0 = unknown; mapper then uses a default class
    PlayerRatings ratings;
    std::optional<SeasonStats> stats;
    bool ratings_from_stats = false;
};

struct Team {
    std::string id;
    std::string league_id;
    std::string city;
    std::string name;
    std::string abbrev;
    std::string arena;
    Rgb888 home_color;
    Rgb888 away_color;
    // Optional club accent. Used for stripes when it differs from the jersey.
    Rgb888 accent_color;
    bool has_accent_color = false;
    // Pants colour. The loader defaults this to home_color when JSON omits it.
    Rgb888 pants_color;
    bool has_pants_color = false;
    std::vector<Player> players;
};

struct LeagueRules {
    // Placeholder for later league-specific rules (KHL nationality limits, etc.).
    std::string notes;
};

struct League {
    std::string id;
    std::string name;
    std::string short_name;
    std::string country;
    std::string pyramid_id;     // country/pyramid key, e.g. "sweden"; empty = closed
    int tier = 1;               // 1 = top flight
    std::string promotes_to;    // league id above this tier; empty if none
    std::string relegates_to;    // league id below this tier; empty if none
    RinkStandard rink_standard = RinkStandard::Nhl;
    LeagueRules rules;
    std::vector<Team> teams;
};

struct WorldDatabase {
    std::string season = "2025-2026";
    std::vector<League> leagues;

    const League* find_league(const std::string& id) const;
    League* find_league(const std::string& id);
    const Team* find_team(const std::string& id) const;
    Team* find_team(const std::string& id);
};

const char* to_string(RinkStandard value);
const char* to_string(Position value);
const char* to_string(Handedness value);
bool parse_rink_standard(const std::string& text, RinkStandard& out);
bool parse_position(const std::string& text, Position& out);
bool parse_handedness(const std::string& text, Handedness& out);
bool is_goalie(const Player& player);

}  // namespace nhl94_world
