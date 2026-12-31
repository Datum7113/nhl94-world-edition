#include "test_harness.hpp"

#include "nhl94_world/promotion.hpp"
#include "nhl94_world/world_db.hpp"

#include <string>

namespace {

const char* kPyramidJson = R"({
  "season": "2025-2026",
  "leagues": [
    {
      "id": "shl", "name": "Swedish Hockey League", "short_name": "SHL",
      "country": "Sweden", "pyramid_id": "sweden", "tier": 1,
      "relegates_to": "hockeyallsvenskan", "rink_standard": "hybrid",
      "teams": [{
        "id": "frolunda", "city": "Gothenburg", "name": "Frolunda HC", "abbrev": "FHC",
        "home_color": [200,16,46], "away_color": [0,84,63],
        "players": [
          {"id":"fhc-g","full_name":"Goalie One","jersey_number":1,"position":"G","handedness":"L",
           "ratings":{"weight":5,"agility":3,"speed":3,"offensive_awareness":0,"defensive_awareness":3,
                      "shot_power":3,"shot_accuracy":0,"checking":0,"stick_handling":0,"passing":3,
                      "endurance":3,"roughness":3,"aggression":3}},
          {"id":"fhc-c","full_name":"Center One","jersey_number":9,"position":"C","handedness":"L",
           "ratings":{"weight":5,"agility":3,"speed":3,"offensive_awareness":3,"defensive_awareness":3,
                      "shot_power":3,"shot_accuracy":3,"checking":3,"stick_handling":3,"passing":3,
                      "endurance":3,"roughness":3,"aggression":3}}
        ]
      }]
    },
    {
      "id": "hockeyallsvenskan", "name": "HockeyAllsvenskan", "short_name": "Allsvenskan",
      "country": "Sweden", "pyramid_id": "sweden", "tier": 2,
      "promotes_to": "shl", "rink_standard": "hybrid",
      "teams": [{
        "id": "bjorkloven", "city": "Umea", "name": "Bjorkloven", "abbrev": "BJO",
        "home_color": [0,90,40], "away_color": [255,255,255],
        "players": [
          {"id":"bjo-g","full_name":"Goalie Two","jersey_number":30,"position":"G","handedness":"L",
           "ratings":{"weight":5,"agility":3,"speed":3,"offensive_awareness":0,"defensive_awareness":3,
                      "shot_power":3,"shot_accuracy":0,"checking":0,"stick_handling":0,"passing":3,
                      "endurance":3,"roughness":3,"aggression":3}},
          {"id":"bjo-c","full_name":"Center Two","jersey_number":19,"position":"C","handedness":"R",
           "ratings":{"weight":5,"agility":3,"speed":3,"offensive_awareness":3,"defensive_awareness":3,
                      "shot_power":3,"shot_accuracy":3,"checking":3,"stick_handling":3,"passing":3,
                      "endurance":3,"roughness":3,"aggression":3}}
        ]
      }]
    },
    {
      "id": "nhl", "name": "National Hockey League", "short_name": "NHL",
      "country": "USA/Canada", "pyramid_id": "nhl", "tier": 1, "rink_standard": "nhl",
      "teams": [{
        "id": "tor", "city": "Toronto", "name": "Maple Leafs", "abbrev": "TOR",
        "home_color": [0,32,91], "away_color": [255,255,255],
        "players": [
          {"id":"tor-g","full_name":"Goalie Three","jersey_number":60,"position":"G","handedness":"L",
           "ratings":{"weight":5,"agility":3,"speed":3,"offensive_awareness":0,"defensive_awareness":3,
                      "shot_power":3,"shot_accuracy":0,"checking":0,"stick_handling":0,"passing":3,
                      "endurance":3,"roughness":3,"aggression":3}},
          {"id":"tor-c","full_name":"Center Three","jersey_number":34,"position":"C","handedness":"L",
           "ratings":{"weight":5,"agility":3,"speed":3,"offensive_awareness":3,"defensive_awareness":3,
                      "shot_power":3,"shot_accuracy":3,"checking":3,"stick_handling":3,"passing":3,
                      "endurance":3,"roughness":3,"aggression":3}}
        ]
      }]
    }
  ]
})";

}  // namespace

void test_promotion() {
    using namespace nhl94_world;

    LoadResult loaded = load_world_json_text(kPyramidJson, "pyramid");
    if (!loaded.ok) {
        std::fprintf(stderr, "pyramid load failed: %s\n", loaded.error.c_str());
    }
    CHECK(loaded.ok);
    CHECK_EQ(loaded.db.find_league("shl")->tier, 1);
    CHECK_EQ(loaded.db.find_league("hockeyallsvenskan")->tier, 2);
    CHECK_EQ(loaded.db.find_league("shl")->relegates_to, std::string("hockeyallsvenskan"));
    CHECK_EQ(loaded.db.find_league("hockeyallsvenskan")->promotes_to, std::string("shl"));
    CHECK_EQ(loaded.db.find_league("shl")->pyramid_id, std::string("sweden"));

    const Team* frolunda_before = loaded.db.find_team("frolunda");
    CHECK(frolunda_before != nullptr);
    const auto home_r = frolunda_before->home_color.r;
    const auto roster_n = frolunda_before->players.size();
    const std::string player_id = frolunda_before->players[0].id;

    const MoveResult swapped = swap_teams(loaded.db, "frolunda", "bjorkloven");
    if (!swapped.ok) {
        std::fprintf(stderr, "swap failed: %s\n", swapped.error.c_str());
    }
    CHECK(swapped.ok);

    const Team* frolunda = loaded.db.find_team("frolunda");
    const Team* bjorkloven = loaded.db.find_team("bjorkloven");
    CHECK(frolunda != nullptr);
    CHECK(bjorkloven != nullptr);
    CHECK_EQ(frolunda->id, std::string("frolunda"));
    CHECK_EQ(bjorkloven->id, std::string("bjorkloven"));
    CHECK_EQ(frolunda->league_id, std::string("hockeyallsvenskan"));
    CHECK_EQ(bjorkloven->league_id, std::string("shl"));
    CHECK_EQ(frolunda->home_color.r, home_r);
    CHECK_EQ(frolunda->players.size(), roster_n);
    CHECK_EQ(frolunda->players[0].id, player_id);
    CHECK_EQ(loaded.db.find_league("shl")->teams.size(), 1u);
    CHECK_EQ(loaded.db.find_league("hockeyallsvenskan")->teams.size(), 1u);
    CHECK_EQ(loaded.db.find_league("shl")->teams[0].id, std::string("bjorkloven"));
    CHECK_EQ(loaded.db.find_league("hockeyallsvenskan")->teams[0].id, std::string("frolunda"));

    const MoveResult promoted = move_team(loaded.db, "frolunda", "shl");
    CHECK(promoted.ok);
    CHECK_EQ(loaded.db.find_team("frolunda")->league_id, std::string("shl"));
    CHECK_EQ(loaded.db.find_team("frolunda")->id, std::string("frolunda"));
    CHECK_EQ(loaded.db.find_league("shl")->teams.size(), 2u);
    CHECK_EQ(loaded.db.find_league("hockeyallsvenskan")->teams.size(), 0u);

    const MoveResult cross = move_team(loaded.db, "tor", "shl");
    CHECK(!cross.ok);

    const MoveResult missing = move_team(loaded.db, "no-such-team", "shl");
    CHECK(!missing.ok);

    const char* bad_link = R"({
      "season": "2025-2026",
      "leagues": [{
        "id": "shl", "name": "SHL", "short_name": "SHL", "country": "Sweden",
        "tier": 1, "relegates_to": "missing-league", "rink_standard": "hybrid",
        "teams": [{
          "id": "frolunda", "city": "Gothenburg", "name": "Frolunda HC", "abbrev": "FHC",
          "home_color": [200,16,46], "away_color": [0,84,63],
          "players": [
            {"id":"fhc-g","full_name":"Goalie One","jersey_number":1,"position":"G","handedness":"L",
             "ratings":{"weight":5,"agility":3,"speed":3,"offensive_awareness":0,"defensive_awareness":3,
                        "shot_power":3,"shot_accuracy":0,"checking":0,"stick_handling":0,"passing":3,
                        "endurance":3,"roughness":3,"aggression":3}}
          ]
        }]
      }]
    })";
    const LoadResult pending_link = load_world_json_text(bad_link, "pending-link");
    CHECK(pending_link.ok);
    CHECK_EQ(pending_link.db.find_league("shl")->relegates_to, std::string("missing-league"));
}
