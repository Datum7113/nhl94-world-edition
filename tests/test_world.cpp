#include "test_harness.hpp"

#include "nhl94_world/rating_map.hpp"
#include "nhl94_world/world_db.hpp"

#include <string>

#ifndef NHL94_WORLD_SAMPLE_JSON
#define NHL94_WORLD_SAMPLE_JSON "data/sample/world_2025_26_sample.json"
#endif

void test_world_loader() {
    using namespace nhl94_world;

    const LoadResult loaded = load_world_json_file(NHL94_WORLD_SAMPLE_JSON);
    if (!loaded.ok) {
        std::fprintf(stderr, "sample load failed: %s\n", loaded.error.c_str());
    }
    CHECK(loaded.ok);
    CHECK_EQ(loaded.db.season, std::string("2025-2026"));
    CHECK_EQ(loaded.db.leagues.size(), 2u);
    CHECK(loaded.db.find_league("nhl") != nullptr);
    CHECK(loaded.db.find_league("shl") != nullptr);
    CHECK_EQ(loaded.db.find_league("nhl")->teams.size(), 2u);
    CHECK_EQ(loaded.db.find_league("shl")->teams.size(), 2u);

    const Team* toronto = loaded.db.find_team("tor");
    CHECK(toronto != nullptr);
    CHECK_EQ(toronto->city, std::string("Toronto"));
    CHECK_EQ(toronto->abbrev, std::string("TOR"));
    CHECK_EQ(toronto->home_color.r, 0);
    CHECK_EQ(toronto->players.size(), 8u);

    const Player* marner = nullptr;
    for (const Player& player : toronto->players) {
        if (player.id == "tor-marner") {
            marner = &player;
        }
    }
    CHECK(marner != nullptr);
    CHECK(marner->ratings_from_stats);
    CHECK(marner->ratings.passing >= 4);
    CHECK_EQ(marner->jersey_number, 16);

    const LoadResult bad_json = load_world_json_text("{", "bad");
    CHECK(!bad_json.ok);

    const LoadResult missing_leagues = load_world_json_text("{\"season\":\"2025-2026\"}", "missing");
    CHECK(!missing_leagues.ok);

    const char* duplicate = R"({
      "season": "2025-2026",
      "leagues": [{
        "id": "nhl", "name": "NHL", "short_name": "NHL", "country": "NA",
        "tier": 1, "rink_standard": "nhl",
        "teams": [{
          "id": "tor", "city": "Toronto", "name": "Maple Leafs", "abbrev": "TOR",
          "home_color": [0,0,0], "away_color": [255,255,255],
          "players": [
            {"id":"g1","full_name":"Goalie One","jersey_number":1,"position":"G","handedness":"L",
             "ratings":{"weight":5,"agility":3,"speed":3,"offensive_awareness":0,"defensive_awareness":3,
                        "shot_power":3,"shot_accuracy":0,"checking":0,"stick_handling":0,"passing":3,
                        "endurance":3,"roughness":3,"aggression":3}},
            {"id":"g1","full_name":"Dup","jersey_number":2,"position":"C","handedness":"L",
             "ratings":{"weight":5,"agility":3,"speed":3,"offensive_awareness":3,"defensive_awareness":3,
                        "shot_power":3,"shot_accuracy":3,"checking":3,"stick_handling":3,"passing":3,
                        "endurance":3,"roughness":3,"aggression":3}}
          ]
        }]
      }]
    })";
    const LoadResult dup = load_world_json_text(duplicate, "dup");
    CHECK(!dup.ok);

    Player mapper_input;
    mapper_input.position = Position::C;
    mapper_input.stats = SeasonStats{};
    mapper_input.stats->games_played = 82;
    mapper_input.stats->goals = 40;
    mapper_input.stats->assists = 50;
    mapper_input.stats->points = 90;
    mapper_input.stats->shots = 240;
    mapper_input.stats->pim = 20;
    mapper_input.stats->plus_minus = 15;
    const PlayerRatings mapped = map_stats_to_ratings(mapper_input);
    CHECK(mapped.offensive_awareness >= 4);
    CHECK(mapped.shot_accuracy >= 3);
    CHECK_EQ(clamp_rating(9), 6);
    CHECK_EQ(weight_class_from_pounds(180), 5);
}
