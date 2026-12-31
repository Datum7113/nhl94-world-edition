#include "test_harness.hpp"

#include "nhl94_world/genesis_color.hpp"
#include "nhl94_world/nhl94_rom.hpp"
#include "nhl94_world/rating_map.hpp"
#include "nhl94_world/world_db.hpp"

#include <string>

#ifndef NHL94_WORLD_SHL_JSON
#define NHL94_WORLD_SHL_JSON "data/leagues/shl_2025_26.json"
#endif

namespace {

void check_shl_encode_inject(const nhl94_world::WorldDatabase& db) {
    using namespace nhl94_world;
    const League* shl = db.find_league("shl");
    CHECK(shl != nullptr);
    CHECK_EQ(shl->teams.size(), 14u);

    std::vector<std::uint8_t> rom = make_synthetic_rom();
    int encoded_ok = 0;
    for (const Team& team : shl->teams) {
        CHECK(team.players.size() >= 6u);
        CHECK(!team.arena.empty());
        const std::uint16_t home_cram = rgb888_to_genesis_cram(team.home_color);
        const std::uint16_t away_cram = rgb888_to_genesis_cram(team.away_color);
        CHECK_EQ(home_cram & 0x1110, 0);
        CHECK_EQ(away_cram & 0x1110, 0);

        const std::vector<Player> match = select_match_roster(team);
        CHECK(match.size() >= 6u);
        CHECK(match.size() <= static_cast<std::size_t>(kNhl94MaxRoster));
        int goalies = 0;
        for (const Player& player : match) {
            if (is_goalie(player)) {
                ++goalies;
            }
            CHECK(player.ratings.offensive_awareness <= 6);
            CHECK(player.ratings.speed <= 6);
        }
        CHECK(goalies >= 1);
        CHECK(goalies <= kNhl94MaxGoalies);

        const EncodedTeamBlock encoded = encode_team_block(team);
        CHECK(encoded.bytes.size() > 0x92);
        CHECK_EQ(encoded.palette_off, 0x000C);
        CHECK_EQ(encoded.player_list_off, 0x0092);

        const Team* opponent = db.find_team(team.id == "frolunda" ? "skelleftea" : "frolunda");
        CHECK(opponent != nullptr);
        const InjectResult injected = inject_match_teams(
            rom.data(), rom.size(), team, *opponent, 0, 1, 0x00080000u);
        if (!injected.ok) {
            std::fprintf(stderr, "SHL inject failed for %s: %s\n", team.id.c_str(),
                         injected.error.c_str());
        }
        CHECK(injected.ok);

        DecodedTeam decoded;
        std::string error;
        CHECK(decode_team_block(rom.data(), rom.size(), injected.home_block_addr, decoded, error));
        CHECK_EQ(decoded.abbrev, team.abbrev);
        CHECK(decoded.players.size() == match.size());
        CHECK(decoded.players[0].position == Position::G);
        ++encoded_ok;
    }
    CHECK_EQ(encoded_ok, 14);
}

}  // namespace

void test_shl_2025_26_import() {
    using namespace nhl94_world;

    set_rating_scale_mode(RatingScaleMode::WorldAbsolute);
    LoadResult loaded = load_world_json_file(NHL94_WORLD_SHL_JSON, RatingScaleMode::WorldAbsolute);
    if (!loaded.ok) {
        std::fprintf(stderr, "SHL JSON load failed: %s\n", loaded.error.c_str());
    }
    CHECK(loaded.ok);
    CHECK_EQ(loaded.db.season, std::string("2025-2026"));
    const League* shl = loaded.db.find_league("shl");
    CHECK(shl != nullptr);
    CHECK_EQ(shl->teams.size(), 14u);
    CHECK_EQ(shl->pyramid_id, std::string("sweden"));
    CHECK_EQ(shl->tier, 1);
    CHECK_EQ(shl->relegates_to, std::string("hockeyallsvenskan"));

    const char* expected_ids[] = {"brynas",     "djurgarden", "farjestad", "frolunda",
                                  "hv71",       "leksand",    "linkoping", "lulea",
                                  "malmo",      "orebro",     "rogle",     "skelleftea",
                                  "timra",      "vaxjo"};
    for (const char* id : expected_ids) {
        CHECK(loaded.db.find_team(id) != nullptr);
    }

    const Team* frolunda = loaded.db.find_team("frolunda");
    CHECK(frolunda != nullptr);
    CHECK_EQ(frolunda->city, std::string("Gothenburg"));
    CHECK_EQ(frolunda->name, std::string("Frölunda HC"));
    CHECK_EQ(frolunda->abbrev, std::string("FHC"));
    CHECK_EQ(frolunda->arena, std::string("Scandinavium"));

    const Team* timra = loaded.db.find_team("timra");
    CHECK(timra != nullptr);
    bool found_dahlen = false;
    int shl_star_oa = 0;
    for (const Player& player : timra->players) {
        if (player.full_name == "Jonathan Dahlén") {
            found_dahlen = true;
            CHECK_EQ(player.jersey_number, 54);
            CHECK(player.ratings_from_stats);
            CHECK(player.ratings.offensive_awareness <= 5);
            shl_star_oa = player.ratings.offensive_awareness;
        }
    }
    CHECK(found_dahlen);

    check_shl_encode_inject(loaded.db);

    apply_rating_scale(loaded.db, RatingScaleMode::LeagueRelative);
    const Team* timra_arcade = loaded.db.find_team("timra");
    CHECK(timra_arcade != nullptr);
    bool found_dahlen_arcade = false;
    for (const Player& player : timra_arcade->players) {
        if (player.full_name == "Jonathan Dahlén") {
            found_dahlen_arcade = true;
            CHECK(player.ratings.offensive_awareness >= shl_star_oa);
            CHECK(player.ratings.offensive_awareness <= 6);
        }
    }
    CHECK(found_dahlen_arcade);
    check_shl_encode_inject(loaded.db);
    set_rating_scale_mode(RatingScaleMode::WorldAbsolute);
}
