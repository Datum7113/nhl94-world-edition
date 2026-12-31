#include "test_harness.hpp"

#include "nhl94_world/genesis_color.hpp"
#include "nhl94_world/nhl94_rom.hpp"
#include "nhl94_world/rating_map.hpp"
#include "nhl94_world/world_db.hpp"

#include <string>

#ifndef NHL94_WORLD_DEL_JSON
#define NHL94_WORLD_DEL_JSON "data/leagues/del_2025_26.json"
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
#ifndef NHL94_WORLD_LIIGA_JSON
#define NHL94_WORLD_LIIGA_JSON "data/leagues/liiga_2025_26.json"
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

void check_alongside_other_leagues(nhl94_world::RatingScaleMode mode) {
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

    LoadResult liiga = load_world_json_file(NHL94_WORLD_LIIGA_JSON, mode);
    if (!liiga.ok) {
        std::fprintf(stderr, "Liiga JSON load failed: %s\n", liiga.error.c_str());
    }
    CHECK(liiga.ok);
    const std::uint8_t liiga_ceiling = mode == RatingScaleMode::LeagueRelative ? 6 : 4;
    check_league_encode_inject(liiga.db, "liiga", 16u, liiga_ceiling);
}

}  // namespace

void test_del_2025_26_import() {
    using namespace nhl94_world;

    set_rating_scale_mode(RatingScaleMode::WorldAbsolute);
    LoadResult loaded = load_world_json_file(NHL94_WORLD_DEL_JSON, RatingScaleMode::WorldAbsolute);
    if (!loaded.ok) {
        std::fprintf(stderr, "DEL JSON load failed: %s\n", loaded.error.c_str());
    }
    CHECK(loaded.ok);
    CHECK_EQ(loaded.db.season, std::string("2025-2026"));
    const League* del = loaded.db.find_league("del");
    CHECK(del != nullptr);
    CHECK_EQ(del->teams.size(), 14u);
    CHECK_EQ(del->pyramid_id, std::string("germany"));
    CHECK_EQ(del->tier, 1);
    CHECK_EQ(del->promotes_to, std::string(""));
    CHECK_EQ(del->relegates_to, std::string("del2"));
    CHECK(del->rink_standard == RinkStandard::Iihf);

    const char* expected_ids[] = {"augsburg", "berlin",     "bremerhaven", "dresden",
                                  "frankfurt", "ingolstadt", "iserlohn",    "koeln",
                                  "mannheim",  "muenchen",   "nuernberg",   "schwenningen",
                                  "straubing", "wolfsburg"};
    for (const char* id : expected_ids) {
        CHECK(loaded.db.find_team(id) != nullptr);
    }

    std::size_t player_count = 0;
    for (const Team& team : del->teams) {
        player_count += team.players.size();
    }
    CHECK_EQ(player_count, 415u);

    const Team* nuernberg = loaded.db.find_team("nuernberg");
    CHECK(nuernberg != nullptr);
    CHECK_EQ(nuernberg->city, std::string("Nürnberg"));
    CHECK_EQ(nuernberg->name, std::string("Nürnberg Ice Tigers"));
    CHECK_EQ(nuernberg->abbrev, std::string("NIT"));
    CHECK_EQ(nuernberg->arena, std::string("PSD Bank Nürnberg Arena"));

    bool found_barratt = false;
    int star_oa = 0;
    std::string star_id;
    for (const Player& player : nuernberg->players) {
        if (player.full_name == "Evan Barratt") {
            found_barratt = true;
            CHECK_EQ(player.jersey_number, 10);
            CHECK(player.position == Position::C);
            CHECK(player.handedness == Handedness::Left);
            CHECK(player.stats.has_value());
            CHECK_EQ(player.stats->games_played, 51);
            CHECK_EQ(player.stats->points, 65);
            CHECK(player.ratings_from_stats);
            CHECK(player.ratings.offensive_awareness <= 4);
            star_oa = player.ratings.offensive_awareness;
            star_id = player.id;
        }
    }
    CHECK(found_barratt);

    const Team* koeln = loaded.db.find_team("koeln");
    CHECK(koeln != nullptr);
    CHECK_EQ(koeln->abbrev, std::string("KEC"));
    bool found_juvonen = false;
    for (const Player& player : koeln->players) {
        if (player.full_name == "Janne Juvonen") {
            found_juvonen = true;
            CHECK_EQ(player.jersey_number, 30);
            CHECK(player.position == Position::G);
            CHECK(player.handedness == Handedness::Left);
            CHECK(player.stats.has_value());
            CHECK_EQ(player.stats->games_played, 32);
            CHECK(player.stats->save_pct > 0.93);
        }
    }
    CHECK(found_juvonen);

    const Team* dresden = loaded.db.find_team("dresden");
    CHECK(dresden != nullptr);
    CHECK_EQ(dresden->abbrev, std::string("DRE"));
    bool found_hudacek = false;
    for (const Player& player : dresden->players) {
        if (player.full_name == "Julius Hudacek") {
            found_hudacek = true;
            CHECK_EQ(player.jersey_number, 35);
            CHECK(player.position == Position::G);
            CHECK(player.handedness == Handedness::Right);
            CHECK(player.stats.has_value());
            CHECK_EQ(player.stats->games_played, 24);
            CHECK(player.stats->save_pct > 0.88);
        }
    }
    CHECK(found_hudacek);

    for (const Team& team : del->teams) {
        for (const Player& player : team.players) {
            CHECK(player.ratings.offensive_awareness <= 4);
            CHECK(player.ratings.speed <= 4);
        }
    }

    check_league_encode_inject(loaded.db, "del", 14u, 4);
    check_alongside_other_leagues(RatingScaleMode::WorldAbsolute);

    apply_rating_scale(loaded.db, RatingScaleMode::LeagueRelative);
    const League* del_arcade = loaded.db.find_league("del");
    CHECK(del_arcade != nullptr);
    bool found_star_arcade = false;
    for (const Team& team : del_arcade->teams) {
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
    check_league_encode_inject(loaded.db, "del", 14u, 6);
    check_alongside_other_leagues(RatingScaleMode::LeagueRelative);
    set_rating_scale_mode(RatingScaleMode::WorldAbsolute);
}
