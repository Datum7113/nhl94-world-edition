#include "test_harness.hpp"

#include "nhl94_world/rating_map.hpp"

#include <cmath>
#include <string>

namespace {

nhl94_world::Player make_skater(int gp, int goals, int assists, int shots, int plus_minus, int pim,
                                nhl94_world::Position position, int weight_lbs) {
    nhl94_world::Player player;
    player.position = position;
    player.weight_lbs = weight_lbs;
    player.stats = nhl94_world::SeasonStats{};
    player.stats->games_played = gp;
    player.stats->goals = goals;
    player.stats->assists = assists;
    player.stats->points = goals + assists;
    player.stats->shots = shots;
    player.stats->plus_minus = plus_minus;
    player.stats->pim = pim;
    return player;
}

nhl94_world::Player make_goalie(int gp, int wins, int shutouts, double gaa, double save_pct,
                                int weight_lbs) {
    nhl94_world::Player player;
    player.position = nhl94_world::Position::G;
    player.weight_lbs = weight_lbs;
    player.stats = nhl94_world::SeasonStats{};
    player.stats->games_played = gp;
    player.stats->wins = wins;
    player.stats->shutouts = shutouts;
    player.stats->gaa = gaa;
    player.stats->save_pct = save_pct;
    return player;
}

bool ratings_in_bounds(const nhl94_world::PlayerRatings& ratings, bool goalie) {
    auto ok = [](int value, int max_value) { return value >= 0 && value <= max_value; };
    if (!ok(ratings.weight, 15)) {
        return false;
    }
    const int abilities[] = {ratings.agility,
                             ratings.speed,
                             ratings.offensive_awareness,
                             ratings.defensive_awareness,
                             ratings.shot_power,
                             ratings.shot_accuracy,
                             ratings.checking,
                             ratings.stick_handling,
                             ratings.passing,
                             ratings.endurance,
                             ratings.roughness,
                             ratings.aggression,
                             ratings.goalie_glove_right,
                             ratings.goalie_glove_left,
                             ratings.goalie_stick_right,
                             ratings.goalie_stick_left,
                             ratings.goalie_puck_control};
    for (int value : abilities) {
        if (!ok(value, 6)) {
            return false;
        }
    }
    if (goalie) {
        return ratings.shot_accuracy == 0 && ratings.checking == 0 && ratings.stick_handling == 0 &&
               ratings.offensive_awareness == 0;
    }
    return true;
}

}  // namespace

void test_rating_calibration() {
    using namespace nhl94_world;

    set_rating_scale_mode(RatingScaleMode::WorldAbsolute);

    CHECK_EQ(core7_league_count(), 7);
    CHECK_EQ(league_calibration("nhl").ability_floor, 0);
    CHECK_EQ(league_calibration("shl").ability_floor, 0);
    CHECK_EQ(league_calibration("del").ability_floor, 0);
    CHECK_EQ(league_calibration("nhl").ability_ceiling, 6);
    CHECK_EQ(league_calibration("khl").ability_ceiling, 5);
    CHECK_EQ(league_calibration("shl").ability_ceiling, 5);
    CHECK_EQ(league_calibration("nl").ability_ceiling, 5);
    CHECK_EQ(league_calibration("liiga").ability_ceiling, 4);
    CHECK_EQ(league_calibration("extraliga").ability_ceiling, 4);
    CHECK_EQ(league_calibration("del").ability_ceiling, 4);
    CHECK(league_calibration("nhl").ability_ceiling > league_calibration("khl").ability_ceiling);
    CHECK(league_calibration("shl").ability_ceiling > league_calibration("liiga").ability_ceiling);
    CHECK_EQ(league_calibration("Czech").ability_ceiling, 4);
    CHECK_EQ(league_calibration("National League").ability_ceiling, 5);
    CHECK_EQ(effective_calibration("shl", RatingScaleMode::LeagueRelative).ability_ceiling, 6);
    CHECK_EQ(effective_calibration("del", RatingScaleMode::LeagueRelative).ability_ceiling, 6);
    CHECK_EQ(effective_calibration("shl", RatingScaleMode::WorldAbsolute).ability_ceiling, 5);

    RatingScaleMode parsed = RatingScaleMode::WorldAbsolute;
    CHECK(parse_rating_scale_mode("arcade", parsed));
    CHECK(parsed == RatingScaleMode::LeagueRelative);
    CHECK(parse_rating_scale_mode("world_absolute", parsed));
    CHECK(parsed == RatingScaleMode::WorldAbsolute);

    const Player nhl_star = make_skater(82, 48, 70, 280, 25, 20, Position::C, 195);
    const Player shl_star = make_skater(52, 28, 36, 160, 18, 16, Position::C, 190);
    const Player liiga_star = make_skater(60, 26, 34, 170, 14, 18, Position::LW, 188);
    const Player nhl_depth = make_skater(70, 8, 12, 90, -4, 30, Position::C, 205);
    const Player del_regular = make_skater(52, 10, 14, 95, 2, 22, Position::RW, 198);
    const Player nhl_grinder = make_skater(28, 0, 1, 14, -24, 6, Position::RW, 178);

    const PlayerRatings nhl_star_r =
        map_stats_to_ratings(nhl_star, "nhl", RatingScaleMode::WorldAbsolute);
    const PlayerRatings shl_star_r =
        map_stats_to_ratings(shl_star, "shl", RatingScaleMode::WorldAbsolute);
    const PlayerRatings liiga_star_r =
        map_stats_to_ratings(liiga_star, "liiga", RatingScaleMode::WorldAbsolute);
    const PlayerRatings nhl_depth_r =
        map_stats_to_ratings(nhl_depth, "nhl", RatingScaleMode::WorldAbsolute);
    const PlayerRatings del_regular_r =
        map_stats_to_ratings(del_regular, "del", RatingScaleMode::WorldAbsolute);
    const PlayerRatings nhl_grinder_r =
        map_stats_to_ratings(nhl_grinder, "nhl", RatingScaleMode::WorldAbsolute);

    CHECK(ratings_in_bounds(nhl_star_r, false));
    CHECK(ratings_in_bounds(shl_star_r, false));
    CHECK(ratings_in_bounds(liiga_star_r, false));
    CHECK(ratings_in_bounds(nhl_depth_r, false));
    CHECK(ratings_in_bounds(del_regular_r, false));
    CHECK(ratings_in_bounds(nhl_grinder_r, false));

    CHECK(skater_attack_score(nhl_star_r) > skater_attack_score(shl_star_r));
    CHECK(skater_attack_score(shl_star_r) > skater_attack_score(liiga_star_r));
    CHECK(nhl_star_r.offensive_awareness >= 5);
    CHECK(nhl_star_r.passing >= 5);
    CHECK(shl_star_r.offensive_awareness >= 4);
    CHECK(shl_star_r.offensive_awareness <= 5);
    CHECK(liiga_star_r.offensive_awareness <= 4);
    CHECK(liiga_star_r.offensive_awareness < nhl_star_r.offensive_awareness);
    CHECK(del_regular_r.offensive_awareness <= 4);
    // Full 0..6 range: a depth grinder can rate 0 or 1 on weaker skills.
    CHECK(nhl_grinder_r.offensive_awareness <= 1);
    CHECK(nhl_grinder_r.passing <= 1);
    CHECK(nhl_depth_r.offensive_awareness < nhl_star_r.offensive_awareness);
    // Top SHL stars stay competitive with NHL depth / middle-six.
    CHECK(skater_attack_score(shl_star_r) + 2 >= skater_attack_score(nhl_depth_r));

    const Player nhl_goalie = make_goalie(55, 32, 6, 2.25, 0.921, 185);
    const Player khl_goalie = make_goalie(50, 28, 5, 2.10, 0.924, 190);
    const Player del_goalie = make_goalie(40, 18, 2, 2.55, 0.912, 188);
    const Player weak_goalie = make_goalie(18, 4, 0, 3.40, 0.878, 180);
    const PlayerRatings nhl_g =
        map_stats_to_ratings(nhl_goalie, "nhl", RatingScaleMode::WorldAbsolute);
    const PlayerRatings khl_g =
        map_stats_to_ratings(khl_goalie, "khl", RatingScaleMode::WorldAbsolute);
    const PlayerRatings del_g =
        map_stats_to_ratings(del_goalie, "del", RatingScaleMode::WorldAbsolute);
    const PlayerRatings weak_g =
        map_stats_to_ratings(weak_goalie, "nhl", RatingScaleMode::WorldAbsolute);
    CHECK(ratings_in_bounds(nhl_g, true));
    CHECK(ratings_in_bounds(khl_g, true));
    CHECK(ratings_in_bounds(del_g, true));
    CHECK(ratings_in_bounds(weak_g, true));
    CHECK(goalie_skill_score(nhl_g) > goalie_skill_score(khl_g));
    CHECK(goalie_skill_score(khl_g) > goalie_skill_score(del_g));
    CHECK(nhl_g.agility >= 5);
    CHECK(del_g.agility <= 4);
    CHECK(weak_g.agility <= 1);

    const PlayerRatings shl_star_arcade =
        map_stats_to_ratings(shl_star, "shl", RatingScaleMode::LeagueRelative);
    const PlayerRatings liiga_star_arcade =
        map_stats_to_ratings(liiga_star, "liiga", RatingScaleMode::LeagueRelative);
    const PlayerRatings del_regular_arcade =
        map_stats_to_ratings(del_regular, "del", RatingScaleMode::LeagueRelative);
    const PlayerRatings nhl_star_arcade =
        map_stats_to_ratings(nhl_star, "nhl", RatingScaleMode::LeagueRelative);
    CHECK(ratings_in_bounds(shl_star_arcade, false));
    CHECK(ratings_in_bounds(liiga_star_arcade, false));
    CHECK(shl_star_arcade.offensive_awareness >= 5);
    CHECK(liiga_star_arcade.offensive_awareness >= 5);
    CHECK(skater_attack_score(shl_star_arcade) > skater_attack_score(shl_star_r));
    CHECK(skater_attack_score(liiga_star_arcade) > skater_attack_score(liiga_star_r));
    CHECK(skater_attack_score(del_regular_arcade) >= skater_attack_score(del_regular_r));
    CHECK_EQ(nhl_star_arcade.offensive_awareness, nhl_star_r.offensive_awareness);
    CHECK_EQ(nhl_star_arcade.passing, nhl_star_r.passing);
    // Arcade: league stars sit on the same top scale as NHL stars.
    CHECK(std::abs(skater_attack_score(shl_star_arcade) - skater_attack_score(nhl_star_arcade)) <= 4);
    CHECK(std::abs(skater_attack_score(liiga_star_arcade) - skater_attack_score(nhl_star_arcade)) <= 6);

    const PlayerRatings again =
        map_stats_to_ratings(nhl_star, "nhl", RatingScaleMode::WorldAbsolute);
    CHECK_EQ(again.offensive_awareness, nhl_star_r.offensive_awareness);
    CHECK_EQ(again.passing, nhl_star_r.passing);
    CHECK_EQ(again.speed, nhl_star_r.speed);
    CHECK_EQ(again.weight, nhl_star_r.weight);
    CHECK_EQ(map_stats_to_ratings(nhl_goalie, "nhl", RatingScaleMode::WorldAbsolute).agility,
             nhl_g.agility);

    CHECK_EQ(weight_class_from_pounds(140), 0);
    CHECK_EQ(weight_class_from_pounds(260), 15);
    CHECK(nhl_star_r.weight >= 6);

    set_rating_scale_mode(RatingScaleMode::WorldAbsolute);
}
