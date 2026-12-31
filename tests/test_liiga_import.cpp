#include "test_harness.hpp"

#include "nhl94_world/genesis_color.hpp"
#include "nhl94_world/nhl94_rom.hpp"
#include "nhl94_world/rating_map.hpp"
#include "nhl94_world/world_db.hpp"

#include <string>

#ifndef NHL94_WORLD_LIIGA_JSON
#define NHL94_WORLD_LIIGA_JSON "data/leagues/liiga_2025_26.json"
#endif
#ifndef NHL94_WORLD_NHL_JSON
#define NHL94_WORLD_NHL_JSON "data/leagues/nhl_2025_26.json"
#endif
#ifndef NHL94_WORLD_SHL_JSON
#define NHL94_WORLD_SHL_JSON "data/leagues/shl_2025_26.json"
#endif
#ifndef NHL94_WORLD_NL_JSON
#define NHL94_WORLD_NL_JSON "data/leagues/nl_2025_26.json"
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

void check_alongside_nhl_shl_nl(nhl94_world::RatingScaleMode mode) {
    using namespace nhl94_world;
    LoadResult nhl = load_world_json_file(NHL94_WORLD_NHL_JSON, mode);
    if (!nhl.ok) {
        std::fprintf(stderr, "NHL JSON load failed: %s\n", nhl.error.c_str());
    }
    CHECK(nhl.ok);
    check_league_encode_inject(nhl.db, "nhl", 32u, 6);

    LoadResult shl = load_world_json_file(NHL94_WORLD_SHL_JSON, mode);
    if (!shl.ok) {
        std::fprintf(stderr, "SHL JSON load failed: %s\n", shl.error.c_str());
    }
    CHECK(shl.ok);
    const std::uint8_t shl_ceiling = mode == RatingScaleMode::LeagueRelative ? 6 : 5;
    check_league_encode_inject(shl.db, "shl", 14u, shl_ceiling);

    LoadResult nl = load_world_json_file(NHL94_WORLD_NL_JSON, mode);
    if (!nl.ok) {
        std::fprintf(stderr, "NL JSON load failed: %s\n", nl.error.c_str());
    }
    CHECK(nl.ok);
    const std::uint8_t nl_ceiling = mode == RatingScaleMode::LeagueRelative ? 6 : 5;
    check_league_encode_inject(nl.db, "nl", 14u, nl_ceiling);
}

}  // namespace

void test_liiga_2025_26_import() {
    using namespace nhl94_world;

    set_rating_scale_mode(RatingScaleMode::WorldAbsolute);
    LoadResult loaded = load_world_json_file(NHL94_WORLD_LIIGA_JSON, RatingScaleMode::WorldAbsolute);
    if (!loaded.ok) {
        std::fprintf(stderr, "Liiga JSON load failed: %s\n", loaded.error.c_str());
    }
    CHECK(loaded.ok);
    CHECK_EQ(loaded.db.season, std::string("2025-2026"));
    const League* liiga = loaded.db.find_league("liiga");
    CHECK(liiga != nullptr);
    CHECK_EQ(liiga->teams.size(), 16u);
    CHECK_EQ(liiga->pyramid_id, std::string("finland"));
    CHECK_EQ(liiga->tier, 1);
    CHECK_EQ(liiga->relegates_to, std::string("mestis"));
    CHECK(liiga->rink_standard == RinkStandard::Iihf);

    const char* expected_ids[] = {"assat",   "hifk",     "hpk",    "ilves",  "jukurit", "jyp",
                                  "kalpa",   "karpat",   "kiekko-espoo", "kookoo", "lukko",
                                  "pelicans", "saipa",   "sport",  "tappara", "tps"};
    for (const char* id : expected_ids) {
        CHECK(loaded.db.find_team(id) != nullptr);
    }

    const Team* tappara = loaded.db.find_team("tappara");
    CHECK(tappara != nullptr);
    CHECK_EQ(tappara->city, std::string("Tampere"));
    CHECK_EQ(tappara->name, std::string("Tappara"));
    CHECK_EQ(tappara->abbrev, std::string("TAP"));
    CHECK_EQ(tappara->arena, std::string("Tampereen Kansi Areena"));

    bool found_rautiainen = false;
    int star_oa = 0;
    std::string star_id;
    for (const Player& player : tappara->players) {
        if (player.full_name == "Benjamin Rautiainen") {
            found_rautiainen = true;
            CHECK_EQ(player.jersey_number, 78);
            CHECK(player.position == Position::LW);
            CHECK(player.handedness == Handedness::Left);
            CHECK(player.stats.has_value());
            CHECK_EQ(player.stats->games_played, 59);
            CHECK_EQ(player.stats->points, 77);
            CHECK(player.ratings_from_stats);
            CHECK(player.ratings.offensive_awareness <= 4);
            star_oa = player.ratings.offensive_awareness;
            star_id = player.id;
        }
    }
    CHECK(found_rautiainen);

    const Team* hifk = loaded.db.find_team("hifk");
    CHECK(hifk != nullptr);
    CHECK_EQ(hifk->abbrev, std::string("IFK"));
    bool found_komuls = false;
    for (const Player& player : hifk->players) {
        if (player.full_name == "Markuss Komuls") {
            found_komuls = true;
            CHECK_EQ(player.jersey_number, 2);
            CHECK(player.position == Position::RD);
            CHECK(player.handedness == Handedness::Right);
        }
    }
    CHECK(found_komuls);

    for (const Team& team : liiga->teams) {
        for (const Player& player : team.players) {
            CHECK(player.ratings.offensive_awareness <= 4);
            CHECK(player.ratings.speed <= 4);
        }
    }

    check_league_encode_inject(loaded.db, "liiga", 16u, 4);
    check_alongside_nhl_shl_nl(RatingScaleMode::WorldAbsolute);

    apply_rating_scale(loaded.db, RatingScaleMode::LeagueRelative);
    const League* liiga_arcade = loaded.db.find_league("liiga");
    CHECK(liiga_arcade != nullptr);
    bool found_star_arcade = false;
    for (const Team& team : liiga_arcade->teams) {
        for (const Player& player : team.players) {
            CHECK(player.ratings.offensive_awareness <= 6);
            if (!star_id.empty() && player.id == star_id) {
                found_star_arcade = true;
                CHECK(player.ratings.offensive_awareness >= star_oa);
                CHECK(player.ratings.offensive_awareness <= 6);
            }
        }
    }
    CHECK(found_star_arcade);
    check_league_encode_inject(loaded.db, "liiga", 16u, 6);
    check_alongside_nhl_shl_nl(RatingScaleMode::LeagueRelative);
    set_rating_scale_mode(RatingScaleMode::WorldAbsolute);
}
