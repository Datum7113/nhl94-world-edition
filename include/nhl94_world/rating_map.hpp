#pragma once

#include "nhl94_world/types.hpp"

#include <string>

namespace nhl94_world {

// WorldAbsolute: Exhibition / Regular Season / Dynasty. Real league levels
// apply (NHL ceiling 6, KHL/SHL/NL 5, Liiga/Extraliga/DEL 4) on the full
// NHL '94 0..6 scale. LeagueRelative (Arcade): every league normalizes to
// ceiling 6 so the best club in each league plays on the same top scale.
enum class RatingScaleMode {
    WorldAbsolute,
    LeagueRelative,
};

// Absolute world-scale calibration for one Core 7 league. NHL is the anchor
// (ceiling 6). KHL / SHL / National League sit one band below; Liiga /
// Czech Extraliga / DEL sit one band below that. Floor is 0 so weaker
// skills and lower-tier players can rate 0 or 1.
struct LeagueCalibration {
    const char* league_id = "nhl";
    int ability_floor = 0;
    int ability_ceiling = 6;
    double elite_points_per_game = 1.25;
    double elite_save_pct = 0.922;
    double replacement_save_pct = 0.888;
};

const LeagueCalibration& league_calibration(const std::string& league_id);
int core7_league_count();
const LeagueCalibration& core7_league_at(int index);

RatingScaleMode current_rating_scale_mode();
void set_rating_scale_mode(RatingScaleMode mode);
const char* to_string(RatingScaleMode mode);
bool parse_rating_scale_mode(const std::string& text, RatingScaleMode& out);

// League calibration after applying the scale mode. LeagueRelative keeps
// each league's elite thresholds and lifts every ceiling to 6.
LeagueCalibration effective_calibration(const std::string& league_id, RatingScaleMode mode);

// Deterministic mapper from 2025-2026 counting stats onto NHL '94 0..6
// ratings. Explicit ratings in JSON always win; this runs only when a player
// record has stats and no ratings object.
PlayerRatings map_stats_to_ratings(const Player& player, const std::string& league_id = "nhl");
PlayerRatings map_stats_to_ratings(const Player& player, const std::string& league_id,
                                   RatingScaleMode mode);

// Recompute ratings for every player whose ratings came from stats.
void apply_rating_scale(WorldDatabase& db, RatingScaleMode mode);

std::uint8_t clamp_rating(int value);
std::uint8_t weight_class_from_pounds(int pounds);

// Sum of the six skating/scoring attributes used by tier-order tests.
int skater_attack_score(const PlayerRatings& ratings);
int goalie_skill_score(const PlayerRatings& ratings);

}  // namespace nhl94_world
