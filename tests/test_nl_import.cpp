#include "test_harness.hpp"

#include "nhl94_world/genesis_color.hpp"
#include "nhl94_world/nhl94_rom.hpp"
#include "nhl94_world/rating_map.hpp"
#include "nhl94_world/world_db.hpp"

#include <string>

#ifndef NHL94_WORLD_NL_JSON
#define NHL94_WORLD_NL_JSON "data/leagues/nl_2025_26.json"
#endif
#ifndef NHL94_WORLD_NHL_JSON
#define NHL94_WORLD_NHL_JSON "data/leagues/nhl_2025_26.json"
#endif
#ifndef NHL94_WORLD_SHL_JSON
#define NHL94_WORLD_SHL_JSON "data/leagues/shl_2025_26.json"
#endif

namespace {

void check_league_encode_inject(const nhl94_world::WorldDatabase& db, const char* league_id,
                                std::size_t team_count, std::uint8_t ceiling) {
    using namespace nhl94_world;
    const League* league = db.find_league(league_id);
    CHECK(league != nullptr);
    CHECK_EQ(league->teams.size(), team_count);

    std::vector<std::uint8_t> rom = make_synthetic_rom();
    int encoded_ok = 0;
    for (const Team& team : league->teams) {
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
            CHECK(player.ratings.offensive_awareness <= ceiling);
            CHECK(player.ratings.speed <= ceiling);
        }
        CHECK(goalies >= 1);
        CHECK(goalies <= kNhl94MaxGoalies);

        const EncodedTeamBlock encoded = encode_team_block(team);
        CHECK(encoded.bytes.size() > 0x92);
        CHECK_EQ(encoded.palette_off, 0x000C);
        CHECK_EQ(encoded.player_list_off, 0x0092);

        const Team* opponent = &league->teams[(encoded_ok + 1) % static_cast<int>(league->teams.size())];
        const InjectResult injected = inject_match_teams(
            rom.data(), rom.size(), team, *opponent, 0, 1, 0x00080000u);
        if (!injected.ok) {
            std::fprintf(stderr, "%s inject failed for %s: %s\n", league_id, team.id.c_str(),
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
    CHECK_EQ(encoded_ok, static_cast<int>(team_count));
}

void check_alongside_nhl_and_shl(nhl94_world::RatingScaleMode mode) {
    using namespace nhl94_world;
    LoadResult nhl = load_world_json_file(NHL94_WORLD_NHL_JSON, mode);
    if (!nhl.ok) {
        std::fprintf(stderr, "NHL JSON load failed: %s\n", nhl.error.c_str());
    }
    CHECK(nhl.ok);
    const std::uint8_t nhl_ceiling = 6;
    check_league_encode_inject(nhl.db, "nhl", 32u, nhl_ceiling);

    LoadResult shl = load_world_json_file(NHL94_WORLD_SHL_JSON, mode);
    if (!shl.ok) {
        std::fprintf(stderr, "SHL JSON load failed: %s\n", shl.error.c_str());
    }
    CHECK(shl.ok);
    const std::uint8_t shl_ceiling = mode == RatingScaleMode::LeagueRelative ? 6 : 5;
    check_league_encode_inject(shl.db, "shl", 14u, shl_ceiling);
}

}  // namespace

void test_nl_2025_26_import() {
    using namespace nhl94_world;

    set_rating_scale_mode(RatingScaleMode::WorldAbsolute);
    LoadResult loaded = load_world_json_file(NHL94_WORLD_NL_JSON, RatingScaleMode::WorldAbsolute);
    if (!loaded.ok) {
        std::fprintf(stderr, "NL JSON load failed: %s\n", loaded.error.c_str());
    }
    CHECK(loaded.ok);
    CHECK_EQ(loaded.db.season, std::string("2025-2026"));
    const League* nl = loaded.db.find_league("nl");
    CHECK(nl != nullptr);
    CHECK_EQ(nl->teams.size(), 14u);
    CHECK_EQ(nl->pyramid_id, std::string("switzerland"));
    CHECK_EQ(nl->tier, 1);
    CHECK_EQ(nl->relegates_to, std::string("swiss_league"));
    CHECK(nl->rink_standard == RinkStandard::Iihf);

    const char* expected_ids[] = {"ajoie",  "ambri",   "bern",     "biel",    "davos",
                                  "fribourg", "geneve", "kloten",   "lausanne", "lugano",
                                  "rapperswil", "scl", "zug",      "zsc"};
    for (const char* id : expected_ids) {
        CHECK(loaded.db.find_team(id) != nullptr);
    }

    const Team* davos = loaded.db.find_team("davos");
    CHECK(davos != nullptr);
    CHECK_EQ(davos->city, std::string("Davos"));
    CHECK_EQ(davos->name, std::string("HC Davos"));
    CHECK_EQ(davos->abbrev, std::string("HCD"));
    CHECK_EQ(davos->arena, std::string("zondacrypto-Arena"));

    const Team* geneve = loaded.db.find_team("geneve");
    CHECK(geneve != nullptr);
    bool found_granlund = false;
    int nl_star_oa = 0;
    std::string star_id;
    for (const Player& player : geneve->players) {
        if (player.full_name == "Markus Granlund") {
            found_granlund = true;
            CHECK_EQ(player.jersey_number, 60);
            CHECK(player.position == Position::C);
            CHECK(player.stats.has_value());
            CHECK_EQ(player.stats->games_played, 49);
            CHECK_EQ(player.stats->points, 54);
            CHECK(player.ratings_from_stats);
            CHECK(player.ratings.offensive_awareness <= 5);
            nl_star_oa = player.ratings.offensive_awareness;
            star_id = player.id;
        }
    }
    CHECK(found_granlund);

    const Team* rapperswil = loaded.db.find_team("rapperswil");
    CHECK(rapperswil != nullptr);
    bool found_graf = false;
    for (const Player& player : rapperswil->players) {
        if (player.full_name == "Marlon Graf") {
            found_graf = true;
            CHECK_EQ(player.jersey_number, 69);
            CHECK(player.position == Position::LW);
            CHECK(player.stats.has_value());
            CHECK_EQ(player.stats->games_played, 52);
        }
    }
    CHECK(found_graf);

    for (const Team& team : nl->teams) {
        for (const Player& player : team.players) {
            CHECK(player.ratings.offensive_awareness <= 5);
            CHECK(player.ratings.speed <= 5);
        }
    }

    check_league_encode_inject(loaded.db, "nl", 14u, 5);
    check_alongside_nhl_and_shl(nhl94_world::RatingScaleMode::WorldAbsolute);

    apply_rating_scale(loaded.db, RatingScaleMode::LeagueRelative);
    const League* nl_arcade = loaded.db.find_league("nl");
    CHECK(nl_arcade != nullptr);
    bool found_star_arcade = false;
    for (const Team& team : nl_arcade->teams) {
        for (const Player& player : team.players) {
            CHECK(player.ratings.offensive_awareness <= 6);
            if (!star_id.empty() && player.id == star_id) {
                found_star_arcade = true;
                CHECK(player.ratings.offensive_awareness >= nl_star_oa);
                CHECK(player.ratings.offensive_awareness <= 6);
            }
        }
    }
    CHECK(found_star_arcade);
    check_league_encode_inject(loaded.db, "nl", 14u, 6);
    check_alongside_nhl_and_shl(nhl94_world::RatingScaleMode::LeagueRelative);
    set_rating_scale_mode(RatingScaleMode::WorldAbsolute);
}
