#include "nhl94_world/rating_map.hpp"

#include <algorithm>
#include <cmath>

namespace nhl94_world {
namespace {

constexpr LeagueCalibration kCore7[] = {
    {"nhl", 0, 6, 1.25, 0.922, 0.888},
    {"khl", 0, 5, 1.10, 0.924, 0.890},
    {"shl", 0, 5, 1.05, 0.922, 0.890},
    {"nl", 0, 5, 1.05, 0.922, 0.890},
    {"liiga", 0, 4, 1.00, 0.920, 0.888},
    {"extraliga", 0, 4, 1.00, 0.920, 0.888},
    {"del", 0, 4, 1.00, 0.920, 0.888},
};

RatingScaleMode g_rating_scale_mode = RatingScaleMode::WorldAbsolute;

std::string normalize_league_id(const std::string& league_id) {
    std::string id = league_id;
    for (char& ch : id) {
        if (ch >= 'A' && ch <= 'Z') {
            ch = static_cast<char>(ch - 'A' + 'a');
        }
    }
    if (id == "national league" || id == "national_league" || id == "swiss" || id == "sui") {
        return "nl";
    }
    if (id == "czech" || id == "czechia" || id == "czech extraliga" || id == "tipsport") {
        return "extraliga";
    }
    if (id == "germany" || id == "deutsche eishockey liga") {
        return "del";
    }
    return id;
}

double clamp01(double value) {
    return std::max(0.0, std::min(1.0, value));
}

int scale_to_league(double skill, const LeagueCalibration& cal) {
    const double clamped = clamp01(skill);
    const double span = static_cast<double>(cal.ability_ceiling - cal.ability_floor);
    return cal.ability_floor + static_cast<int>(std::lround(clamped * span));
}

double usage_factor(int games_played) {
    if (games_played <= 0) {
        return 0.40;
    }
    return std::max(0.45, std::min(1.0, static_cast<double>(games_played) / 41.0));
}

}  // namespace

std::uint8_t clamp_rating(int value) {
    return static_cast<std::uint8_t>(std::max(0, std::min(6, value)));
}

std::uint8_t weight_class_from_pounds(int pounds) {
    const int cls = static_cast<int>(std::lround((pounds - 140) / 8.0));
    return static_cast<std::uint8_t>(std::max(0, std::min(15, cls)));
}

int core7_league_count() {
    return static_cast<int>(sizeof(kCore7) / sizeof(kCore7[0]));
}

const LeagueCalibration& core7_league_at(int index) {
    return kCore7[index];
}

const LeagueCalibration& league_calibration(const std::string& league_id) {
    const std::string id = normalize_league_id(league_id);
    for (const LeagueCalibration& cal : kCore7) {
        if (id == cal.league_id) {
            return cal;
        }
    }
    return kCore7[0];
}

RatingScaleMode current_rating_scale_mode() {
    return g_rating_scale_mode;
}

void set_rating_scale_mode(RatingScaleMode mode) {
    g_rating_scale_mode = mode;
}

const char* to_string(RatingScaleMode mode) {
    return mode == RatingScaleMode::LeagueRelative ? "league_relative" : "world_absolute";
}

bool parse_rating_scale_mode(const std::string& text, RatingScaleMode& out) {
    std::string id = text;
    for (char& ch : id) {
        if (ch >= 'A' && ch <= 'Z') {
            ch = static_cast<char>(ch - 'A' + 'a');
        }
    }
    if (id == "world_absolute" || id == "worldabsolute" || id == "absolute" || id == "world") {
        out = RatingScaleMode::WorldAbsolute;
        return true;
    }
    if (id == "league_relative" || id == "leaguerelative" || id == "arcade" || id == "relative") {
        out = RatingScaleMode::LeagueRelative;
        return true;
    }
    return false;
}

LeagueCalibration effective_calibration(const std::string& league_id, RatingScaleMode mode) {
    LeagueCalibration cal = league_calibration(league_id);
    cal.ability_floor = 0;
    if (mode == RatingScaleMode::LeagueRelative) {
        cal.ability_ceiling = 6;
    }
    return cal;
}

int skater_attack_score(const PlayerRatings& ratings) {
    return ratings.offensive_awareness + ratings.shot_accuracy + ratings.shot_power +
           ratings.stick_handling + ratings.passing + ratings.speed;
}

int goalie_skill_score(const PlayerRatings& ratings) {
    return ratings.agility + ratings.defensive_awareness + ratings.goalie_puck_control +
           ratings.goalie_stick_right + ratings.goalie_stick_left + ratings.goalie_glove_right +
           ratings.goalie_glove_left;
}

PlayerRatings map_stats_to_ratings(const Player& player, const std::string& league_id) {
    return map_stats_to_ratings(player, league_id, current_rating_scale_mode());
}

PlayerRatings map_stats_to_ratings(const Player& player, const std::string& league_id,
                                   RatingScaleMode mode) {
    const LeagueCalibration cal = effective_calibration(league_id, mode);
    PlayerRatings ratings;
    ratings.weight = player.weight_lbs > 0 ? weight_class_from_pounds(player.weight_lbs) : 5;

    const SeasonStats stats = player.stats.value_or(SeasonStats{});
    const int gp = std::max(0, stats.games_played);
    const double usage = usage_factor(gp);
    const int denom = std::max(1, gp);

    if (is_goalie(player)) {
        const double save = stats.save_pct > 0.0 ? stats.save_pct : 0.900;
        const double gaa = stats.gaa > 0.0 ? stats.gaa : 3.00;
        const double save_span = std::max(0.010, cal.elite_save_pct - cal.replacement_save_pct);
        double skill = clamp01((save - cal.replacement_save_pct) / save_span);
        skill = clamp01(skill * 0.75 + clamp01((3.20 - gaa) / 1.10) * 0.25);
        skill *= usage;
        if (stats.shutouts >= 4) {
            skill = clamp01(skill + 0.06);
        }
        const int core = scale_to_league(skill, cal);
        const int support = scale_to_league(clamp01(skill * 0.85 + 0.10), cal);
        ratings.agility = clamp_rating(core);
        ratings.speed = clamp_rating(std::max(0, support - 1));
        ratings.offensive_awareness = 0;
        ratings.defensive_awareness = clamp_rating(core);
        ratings.goalie_puck_control = clamp_rating(support);
        ratings.shot_power = ratings.goalie_puck_control;
        ratings.shot_accuracy = 0;
        ratings.checking = 0;
        ratings.stick_handling = 0;
        ratings.goalie_stick_right = clamp_rating(core);
        ratings.goalie_stick_left = clamp_rating(core);
        ratings.goalie_glove_right = clamp_rating(core);
        ratings.goalie_glove_left = clamp_rating(support);
        ratings.endurance = ratings.goalie_stick_right;
        ratings.roughness = ratings.goalie_stick_left;
        ratings.passing = ratings.goalie_glove_right;
        ratings.aggression = ratings.goalie_glove_left;
        return ratings;
    }

    const double ppg = static_cast<double>(stats.points) / denom;
    const double gpg = static_cast<double>(stats.goals) / denom;
    const double apg = static_cast<double>(stats.assists) / denom;
    const double spg = static_cast<double>(stats.shots) / denom;
    const double pimpg = static_cast<double>(stats.pim) / denom;

    double offense = clamp01(ppg / cal.elite_points_per_game);
    double finishing = clamp01(gpg / (cal.elite_points_per_game * 0.48));
    double playmaking = clamp01(apg / (cal.elite_points_per_game * 0.62));
    double shooting = clamp01(spg / 3.4);
    offense *= usage;
    finishing *= usage;
    playmaking *= usage;
    shooting *= usage;

    double defense = 0.45;
    if (stats.plus_minus >= 20) {
        defense = 0.90;
    } else if (stats.plus_minus >= 8) {
        defense = 0.72;
    } else if (stats.plus_minus >= 0) {
        defense = 0.58;
    } else if (stats.plus_minus <= -20) {
        defense = 0.28;
    }
    if (player.position == Position::LD || player.position == Position::RD) {
        defense = clamp01(defense + 0.12);
        offense = clamp01(offense * 0.82 + 0.08);
    }

    const double compete = clamp01(0.40 + pimpg * 0.35 + (player.weight_lbs >= 210 ? 0.12 : 0.0));
    const double skating = clamp01(0.42 + offense * 0.40 + shooting * 0.18);

    ratings.offensive_awareness = clamp_rating(scale_to_league(offense, cal));
    ratings.shot_accuracy = clamp_rating(scale_to_league(clamp01(finishing * 0.55 + shooting * 0.45), cal));
    ratings.shot_power = clamp_rating(scale_to_league(clamp01(finishing * 0.70 + shooting * 0.30), cal));
    ratings.passing = clamp_rating(scale_to_league(playmaking, cal));
    ratings.stick_handling = clamp_rating(scale_to_league(clamp01(offense * 0.65 + playmaking * 0.35), cal));
    ratings.speed = clamp_rating(scale_to_league(skating, cal));
    ratings.agility = clamp_rating(scale_to_league(clamp01(skating * 0.85 + playmaking * 0.15), cal));
    ratings.defensive_awareness = clamp_rating(scale_to_league(defense * usage + 0.15, cal));
    ratings.checking = clamp_rating(scale_to_league(compete, cal));
    ratings.endurance = clamp_rating(scale_to_league(clamp01(0.45 + usage * 0.50), cal));
    ratings.roughness = clamp_rating(scale_to_league(compete, cal));
    ratings.aggression = ratings.roughness;
    return ratings;
}

void apply_rating_scale(WorldDatabase& db, RatingScaleMode mode) {
    for (League& league : db.leagues) {
        for (Team& team : league.teams) {
            for (Player& player : team.players) {
                if (!player.ratings_from_stats || !player.stats) {
                    continue;
                }
                player.ratings = map_stats_to_ratings(player, league.id, mode);
            }
        }
    }
}

}  // namespace nhl94_world
