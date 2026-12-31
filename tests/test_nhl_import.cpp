#include "test_harness.hpp"

#include "nhl94_world/genesis_color.hpp"
#include "nhl94_world/nhl94_rom.hpp"
#include "nhl94_world/rating_map.hpp"
#include "nhl94_world/world_db.hpp"

#include <string>

#ifndef NHL94_WORLD_NHL_JSON
#define NHL94_WORLD_NHL_JSON "data/leagues/nhl_2025_26.json"
#endif

namespace {

void check_nhl_encode_inject(const nhl94_world::WorldDatabase& db) {
    using namespace nhl94_world;
    const League* nhl = db.find_league("nhl");
    CHECK(nhl != nullptr);
    CHECK_EQ(nhl->teams.size(), 32u);

    std::vector<std::uint8_t> rom = make_synthetic_rom();
    int encoded_ok = 0;
    for (const Team& team : nhl->teams) {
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

        const Team* opponent = db.find_team(team.id == "tor" ? "mtl" : "tor");
        CHECK(opponent != nullptr);
        const InjectResult injected = inject_match_teams(
            rom.data(), rom.size(), team, *opponent, 0, 1, 0x00080000u);
        if (!injected.ok) {
            std::fprintf(stderr, "inject failed for %s: %s\n", team.id.c_str(),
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
    CHECK_EQ(encoded_ok, 32);
}

}  // namespace

void test_nhl_2025_26_import() {
    using namespace nhl94_world;

    set_rating_scale_mode(RatingScaleMode::WorldAbsolute);
    LoadResult loaded = load_world_json_file(NHL94_WORLD_NHL_JSON, RatingScaleMode::WorldAbsolute);
    if (!loaded.ok) {
        std::fprintf(stderr, "NHL JSON load failed: %s\n", loaded.error.c_str());
    }
    CHECK(loaded.ok);
    CHECK_EQ(loaded.db.season, std::string("2025-2026"));
    const League* nhl = loaded.db.find_league("nhl");
    CHECK(nhl != nullptr);
    CHECK_EQ(nhl->teams.size(), 32u);

    const Team* utah = loaded.db.find_team("uta");
    CHECK(utah != nullptr);
    CHECK_EQ(utah->city, std::string("Utah"));
    CHECK_EQ(utah->name, std::string("Mammoth"));
    CHECK_EQ(utah->abbrev, std::string("UTA"));
    CHECK_EQ(utah->arena, std::string("Delta Center"));

    const Team* toronto = loaded.db.find_team("tor");
    CHECK(toronto != nullptr);
    bool found_matthews = false;
    for (const Player& player : toronto->players) {
        if (player.full_name == "Auston Matthews") {
            found_matthews = true;
            CHECK_EQ(player.jersey_number, 34);
            CHECK(player.ratings_from_stats);
            CHECK(player.ratings.offensive_awareness >= 4);
        }
    }
    CHECK(found_matthews);

    const Team* pittsburgh = loaded.db.find_team("pit");
    CHECK(pittsburgh != nullptr);
    bool found_livanavage = false;
    bool found_gustafsson = false;
    for (const Player& player : pittsburgh->players) {
        if (player.full_name == "Jake Livanavage") {
            found_livanavage = true;
            CHECK_EQ(player.jersey_number, 57);
            CHECK(player.position == Position::LD);
            CHECK(player.handedness == Handedness::Left);
        }
        if (player.full_name == "David Gustafsson") {
            found_gustafsson = true;
            CHECK_EQ(player.jersey_number, 13);
            CHECK(player.handedness == Handedness::Left);
        }
    }
    CHECK(found_livanavage);
    CHECK(found_gustafsson);

    const Team* anaheim = loaded.db.find_team("ana");
    CHECK(anaheim != nullptr);
    bool found_wahlberg = false;
    for (const Player& player : anaheim->players) {
        if (player.full_name == "Anton Wahlberg") {
            found_wahlberg = true;
            CHECK_EQ(player.jersey_number, 24);
            CHECK(player.handedness == Handedness::Left);
        }
    }
    CHECK(found_wahlberg);

    check_nhl_encode_inject(loaded.db);

    apply_rating_scale(loaded.db, RatingScaleMode::LeagueRelative);
    const Team* toronto_arcade = loaded.db.find_team("tor");
    CHECK(toronto_arcade != nullptr);
    bool found_matthews_arcade = false;
    for (const Player& player : toronto_arcade->players) {
        if (player.full_name == "Auston Matthews") {
            found_matthews_arcade = true;
            CHECK(player.ratings.offensive_awareness >= 4);
        }
    }
    CHECK(found_matthews_arcade);
    check_nhl_encode_inject(loaded.db);
    set_rating_scale_mode(RatingScaleMode::WorldAbsolute);
}
