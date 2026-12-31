#include "test_harness.hpp"

#include "nhl94_world/genesis_color.hpp"
#include "nhl94_world/nhl94_rom.hpp"
#include "nhl94_world/rating_map.hpp"
#include "nhl94_world/world_db.hpp"

#include <string>
#include <unordered_set>

#ifndef NHL94_WORLD_KHL_JSON
#define NHL94_WORLD_KHL_JSON "data/leagues/khl_2025_26.json"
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
#ifndef NHL94_WORLD_DEL_JSON
#define NHL94_WORLD_DEL_JSON "data/leagues/del_2025_26.json"
#endif
#ifndef NHL94_WORLD_EXTRALIGA_JSON
#define NHL94_WORLD_EXTRALIGA_JSON "data/leagues/extraliga_2025_26.json"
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
        CHECK_EQ(match.size(), static_cast<std::size_t>(kNhl94MaxRoster));
        int goalies = 0;
        std::unordered_set<int> jerseys;
        for (const Player& player : match) {
            if (is_goalie(player)) {
                ++goalies;
            }
            CHECK(jerseys.insert(player.jersey_number).second);
            CHECK(player.ratings.offensive_awareness <= ceiling);
            CHECK(player.ratings.speed <= ceiling);
        }
        CHECK(goalies >= 1);
        CHECK(goalies <= kNhl94MaxGoalies);
        CHECK_EQ(jerseys.size(), match.size());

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

    LoadResult del = load_world_json_file(NHL94_WORLD_DEL_JSON, mode);
    if (!del.ok) {
        std::fprintf(stderr, "DEL JSON load failed: %s\n", del.error.c_str());
    }
    CHECK(del.ok);
    const std::uint8_t del_ceiling = mode == RatingScaleMode::LeagueRelative ? 6 : 4;
    check_league_encode_inject(del.db, "del", 14u, del_ceiling);

    LoadResult extraliga = load_world_json_file(NHL94_WORLD_EXTRALIGA_JSON, mode);
    if (!extraliga.ok) {
        std::fprintf(stderr, "Extraliga JSON load failed: %s\n", extraliga.error.c_str());
    }
    CHECK(extraliga.ok);
    const std::uint8_t extraliga_ceiling = mode == RatingScaleMode::LeagueRelative ? 6 : 4;
    check_league_encode_inject(extraliga.db, "extraliga", 14u, extraliga_ceiling);
}

}  // namespace

void test_khl_2025_26_import() {
    using namespace nhl94_world;

    set_rating_scale_mode(RatingScaleMode::WorldAbsolute);
    LoadResult loaded = load_world_json_file(NHL94_WORLD_KHL_JSON, RatingScaleMode::WorldAbsolute);
    if (!loaded.ok) {
        std::fprintf(stderr, "KHL JSON load failed: %s\n", loaded.error.c_str());
    }
    CHECK(loaded.ok);
    CHECK_EQ(loaded.db.season, std::string("2025-2026"));
    const League* khl = loaded.db.find_league("khl");
    CHECK(khl != nullptr);
    CHECK_EQ(khl->teams.size(), 22u);
    CHECK_EQ(khl->pyramid_id, std::string("khl"));
    CHECK_EQ(khl->tier, 1);
    CHECK_EQ(khl->promotes_to, std::string(""));
    CHECK_EQ(khl->relegates_to, std::string(""));
    CHECK(khl->rink_standard == RinkStandard::Iihf);

    const char* expected_ids[] = {
        "admiral",   "ak-bars",    "amur",     "avangard",         "avtomobilist",
        "barys",     "cska",       "dinamo-minsk", "dynamo-moscow", "lada",
        "lokomotiv", "metallurg",  "neftekhimik", "salavat",      "severstal",
        "shanghai-dragons", "sibir", "ska",  "sochi",            "spartak",
        "torpedo",   "traktor"};
    for (const char* id : expected_ids) {
        CHECK(loaded.db.find_team(id) != nullptr);
    }
    CHECK(loaded.db.find_team("vityaz") == nullptr);
    CHECK(loaded.db.find_team("kunlun") == nullptr);

    std::size_t player_count = 0;
    std::unordered_set<std::string> abbrevs;
    for (const Team& team : khl->teams) {
        player_count += team.players.size();
        CHECK_EQ(team.abbrev.size(), 3u);
        CHECK(abbrevs.insert(team.abbrev).second);
        for (char ch : team.abbrev) {
            CHECK(ch >= 'A' && ch <= 'Z');
        }
    }
    CHECK_EQ(player_count, 872u);
    CHECK_EQ(abbrevs.size(), 22u);

    const Team* lokomotiv = loaded.db.find_team("lokomotiv");
    CHECK(lokomotiv != nullptr);
    CHECK_EQ(lokomotiv->city, std::string("Yaroslavl"));
    CHECK_EQ(lokomotiv->name, std::string("Lokomotiv Yaroslavl"));
    CHECK_EQ(lokomotiv->abbrev, std::string("LOK"));
    CHECK_EQ(lokomotiv->arena, std::string("Arena-2000 Lokomotiv"));

    bool found_isayev = false;
    int star_oa = 0;
    std::string star_id;
    for (const Player& player : lokomotiv->players) {
        if (player.full_name == "Daniil A. Isayev") {
            found_isayev = true;
            CHECK_EQ(player.jersey_number, 92);
            CHECK(player.position == Position::G);
            CHECK(player.handedness == Handedness::Left);
            CHECK(player.stats.has_value());
            CHECK_EQ(player.stats->games_played, 56);
            CHECK(player.stats->save_pct > 0.92);
            CHECK(player.ratings_from_stats);
            CHECK(player.ratings.agility <= 5);
            star_oa = player.ratings.agility;
            star_id = player.id;
        }
        if (player.full_name == "Alexander Radulov") {
            CHECK_EQ(player.jersey_number, 47);
            CHECK(player.position == Position::LW);
            CHECK(player.handedness == Handedness::Left);
            CHECK(player.stats.has_value());
            CHECK_EQ(player.stats->games_played, 64);
            CHECK_EQ(player.stats->points, 52);
        }
    }
    CHECK(found_isayev);

    const Team* minsk = loaded.db.find_team("dinamo-minsk");
    CHECK(minsk != nullptr);
    CHECK_EQ(minsk->abbrev, std::string("DMN"));
    CHECK_EQ(minsk->arena, std::string("Minsk-Arena"));
    bool found_anas = false;
    for (const Player& player : minsk->players) {
        if (player.full_name == "Sam Anas") {
            found_anas = true;
            CHECK_EQ(player.jersey_number, 7);
            CHECK(player.position == Position::RW);
            CHECK(player.handedness == Handedness::Right);
            CHECK(player.stats.has_value());
            CHECK_EQ(player.stats->games_played, 67);
            CHECK_EQ(player.stats->points, 89);
            CHECK(player.ratings.offensive_awareness <= 5);
        }
    }
    CHECK(found_anas);

    const Team* dragons = loaded.db.find_team("shanghai-dragons");
    CHECK(dragons != nullptr);
    CHECK_EQ(dragons->abbrev, std::string("SHD"));
    CHECK_EQ(dragons->city, std::string("Shanghai"));
    CHECK_EQ(dragons->arena, std::string("SKA Arena"));
    CHECK_EQ(dragons->name, std::string("Shanghai Dragons"));

    const Team* barys = loaded.db.find_team("barys");
    CHECK(barys != nullptr);
    CHECK_EQ(barys->abbrev, std::string("BAR"));
    bool found_scheel = false;
    for (const Player& player : barys->players) {
        if (player.full_name == "Adam Scheel") {
            found_scheel = true;
            CHECK_EQ(player.jersey_number, 41);
            CHECK(player.position == Position::G);
            CHECK(player.handedness == Handedness::Left);
            CHECK(player.stats.has_value());
            CHECK_EQ(player.stats->games_played, 32);
            CHECK(player.stats->save_pct > 0.90);
        }
    }
    CHECK(found_scheel);

    const Team* sibir = loaded.db.find_team("sibir");
    CHECK(sibir != nullptr);
    CHECK_EQ(sibir->city, std::string("Novosibirsk"));
    bool found_domingue = false;
    for (const Player& player : sibir->players) {
        if (player.full_name == "Louis Domingue") {
            found_domingue = true;
            CHECK_EQ(player.jersey_number, 70);
            CHECK(player.position == Position::G);
            CHECK(player.handedness == Handedness::Right);
            CHECK(player.stats.has_value());
            CHECK_EQ(player.stats->games_played, 11);
        }
    }
    CHECK(found_domingue);

    const Team* metallurg = loaded.db.find_team("metallurg");
    CHECK(metallurg != nullptr);
    CHECK_EQ(metallurg->abbrev, std::string("MMG"));
    CHECK_EQ(metallurg->arena, std::string("Arena Metallurg"));

    for (const Team& team : khl->teams) {
        for (const Player& player : team.players) {
            CHECK(player.ratings.offensive_awareness <= 5);
            CHECK(player.ratings.speed <= 5);
        }
    }

    check_league_encode_inject(loaded.db, "khl", 22u, 5);
    check_alongside_other_leagues(RatingScaleMode::WorldAbsolute);

    apply_rating_scale(loaded.db, RatingScaleMode::LeagueRelative);
    const League* khl_arcade = loaded.db.find_league("khl");
    CHECK(khl_arcade != nullptr);
    bool found_star_arcade = false;
    for (const Team& team : khl_arcade->teams) {
        for (const Player& player : team.players) {
            CHECK(player.ratings.offensive_awareness <= 6);
            if (!star_id.empty() && player.id == star_id) {
                found_star_arcade = true;
                CHECK(player.ratings.agility >= star_oa);
                CHECK(player.ratings.agility <= 6);
            }
        }
    }
    CHECK(found_star_arcade);
    check_league_encode_inject(loaded.db, "khl", 22u, 6);
    check_alongside_other_leagues(RatingScaleMode::LeagueRelative);
    set_rating_scale_mode(RatingScaleMode::WorldAbsolute);
}
