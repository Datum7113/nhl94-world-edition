#include "test_harness.hpp"

#include "nhl94_world/season.hpp"
#include "nhl94_world/world_db.hpp"

#include <cstdio>
#include <fstream>
#include <iterator>
#include <string>

#ifndef NHL94_WORLD_LEAGUE_DIR
#define NHL94_WORLD_LEAGUE_DIR "data/leagues"
#endif

namespace {

std::string temp_save_path() {
    return "season_test_save.json";
}

int games_for(const nhl94_world::SeasonState& state, const std::string& club, const std::string& phase) {
    int n = 0;
    for (const nhl94_world::SeasonGame& game : state.games) {
        if (game.phase == phase && (game.home == club || game.away == club)) {
            ++n;
        }
    }
    return n;
}

}  // namespace

void test_season() {
    const nhl94_world::LoadResult loaded = nhl94_world::load_league_directory(
        NHL94_WORLD_LEAGUE_DIR, nhl94_world::RatingScaleMode::WorldAbsolute);
    CHECK(loaded.ok);
    if (!loaded.ok) {
        std::fprintf(stderr, "season leagues: %s\n", loaded.error.c_str());
        return;
    }

    const char* leagues[] = {"nhl", "shl", "nl", "liiga", "del", "extraliga", "khl"};
    const char* clubs[] = {"TOR", "BIF", "AJO", "ASS", "AEV", "KOM", "SKA"};
    for (int i = 0; i < 7; ++i) {
        nhl94_world::SeasonState state;
        std::string error;
        CHECK(nhl94_world::season_create(loaded.db, leagues[i], clubs[i], 42, state, error));
        const nhl94_world::SeasonRules rules = nhl94_world::season_rules(leagues[i]);
        const nhl94_world::League* league = loaded.db.find_league(leagues[i]);
        CHECK(league != nullptr);
        if (!league) {
            continue;
        }
        for (const nhl94_world::Team& team : league->teams) {
            CHECK_EQ(games_for(state, team.abbrev, "regular"), rules.games_per_team);
            if (rules.preseason_games > 0) {
                CHECK_EQ(games_for(state, team.abbrev, "preseason"), rules.preseason_games);
            } else {
                CHECK_EQ(games_for(state, team.abbrev, "preseason"), 0);
            }
        }
    }

    // Same seed produces the same simulated regular-season scores.
    nhl94_world::SeasonState a;
    nhl94_world::SeasonState b;
    std::string error;
    CHECK(nhl94_world::season_create(loaded.db, "shl", "BIF", 99, a, error));
    CHECK(nhl94_world::season_create(loaded.db, "shl", "BIF", 99, b, error));
    const std::string path_a = "season_test_a.json";
    const std::string path_b = "season_test_b.json";
    int compared = 0;
    while (compared < 12) {
        const int ia = nhl94_world::season_next_game(a);
        const int ib = nhl94_world::season_next_game(b);
        CHECK(ia >= 0 && ib >= 0);
        if (ia < 0 || ib < 0) {
            break;
        }
        CHECK(nhl94_world::season_sim_game(loaded.db, a, a.games[static_cast<std::size_t>(ia)].id, path_a,
                                           error));
        CHECK(nhl94_world::season_sim_game(loaded.db, b, b.games[static_cast<std::size_t>(ib)].id, path_b,
                                           error));
        CHECK_EQ(a.games[static_cast<std::size_t>(ia)].home_goals,
                 b.games[static_cast<std::size_t>(ib)].home_goals);
        CHECK_EQ(a.games[static_cast<std::size_t>(ia)].away_goals,
                 b.games[static_cast<std::size_t>(ib)].away_goals);
        ++compared;
    }

    // The save already contains the result when season_sim_game returns.
    {
        std::ifstream in(path_a);
        CHECK(static_cast<bool>(in));
        std::string text((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
        CHECK(text.find("\"done\": true") != std::string::npos);
        CHECK(text.find("\"by\": \"sim\"") != std::string::npos);
    }

    // Standings points: a regulation win is 3 in the SHL and 2 in the NHL.
    nhl94_world::SeasonState shl;
    CHECK(nhl94_world::season_create(loaded.db, "shl", "BIF", 7, shl, error));
    CHECK(nhl94_world::season_sim_to_user_game(loaded.db, shl, "", error));
    const int first = nhl94_world::season_next_game(shl);
    CHECK(first >= 0);
    if (first >= 0) {
        const int game_id = shl.games[static_cast<std::size_t>(first)].id;
        const std::string home = shl.games[static_cast<std::size_t>(first)].home;
        CHECK(nhl94_world::season_begin_played_game(shl, game_id, "1p", "", error));
        CHECK(nhl94_world::season_finish_played_game(loaded.db, shl, game_id, 4, 1, 30, 20, "", error));
        CHECK_EQ(shl.games[static_cast<std::size_t>(first)].decided_by, std::string("1p"));
        CHECK_EQ(shl.last_choice, std::string("1p"));
        const auto rows = nhl94_world::season_standings(loaded.db, shl);
        bool found = false;
        for (const nhl94_world::SeasonStanding& row : rows) {
            if (row.abbrev == home && row.gp == 1) {
                CHECK_EQ(row.pts, 3);
                found = true;
            }
        }
        CHECK(found);
    }

    nhl94_world::SeasonState nhl;
    CHECK(nhl94_world::season_create(loaded.db, "nhl", "TOR", 7, nhl, error));
    // Sim forward until a regular-season game is next, then force nothing:
    // check the points rule on the first finished regular game after one sim batch.
    CHECK(nhl94_world::season_sim_to_user_game(loaded.db, nhl, "", error));
    // Preseason games do not count. Sim the chosen club's preseason games, then
    // the games before its first regular-season game.
    while (nhl.phase == "preseason") {
        const int index = nhl94_world::season_next_game(nhl);
        CHECK(index >= 0);
        if (index < 0) {
            break;
        }
        CHECK(nhl94_world::season_sim_game(loaded.db, nhl, nhl.games[static_cast<std::size_t>(index)].id, "",
                                           error));
        CHECK(nhl94_world::season_sim_to_user_game(loaded.db, nhl, "", error));
    }
    const auto nhl_rows = nhl94_world::season_standings(loaded.db, nhl);
    int nhl_games = 0;
    for (const nhl94_world::SeasonStanding& row : nhl_rows) {
        nhl_games += row.gp;
    }
    CHECK(nhl_games > 0);
    for (const nhl94_world::SeasonStanding& row : nhl_rows) {
        CHECK_EQ(row.pts, row.wins * 2 + row.otl);
    }

    // A played game left in progress is resolved by the fixed-seed sim on reload.
    nhl94_world::SeasonState live;
    CHECK(nhl94_world::season_create(loaded.db, "khl", "SKA", 1234, live, error));
    CHECK(nhl94_world::season_sim_to_user_game(loaded.db, live, "", error));
    const int user_index = nhl94_world::season_next_game(live);
    CHECK(user_index >= 0);
    if (user_index >= 0) {
        const int game_id = live.games[static_cast<std::size_t>(user_index)].id;
        const std::string path = temp_save_path();
        CHECK(nhl94_world::season_begin_played_game(live, game_id, "2p", path, error));
        CHECK_EQ(live.last_choice, std::string("2p"));
        nhl94_world::SeasonState pending;
        CHECK(nhl94_world::season_read(path, pending, error));
        CHECK_EQ(pending.in_progress_id, game_id);
        CHECK_EQ(pending.in_progress_choice, std::string("2p"));
        CHECK_EQ(pending.last_choice, std::string("2p"));
        nhl94_world::SeasonState reloaded;
        CHECK(nhl94_world::season_load(path, loaded.db, reloaded, error));
        const nhl94_world::SeasonGame* resolved = nullptr;
        for (const nhl94_world::SeasonGame& game : reloaded.games) {
            if (game.id == game_id) {
                resolved = &game;
            }
        }
        CHECK(resolved != nullptr);
        if (resolved) {
            CHECK(resolved->done);
            CHECK_EQ(resolved->decided_by, std::string("reload-sim"));
        }
        CHECK_EQ(reloaded.in_progress_id, -1);
        // A second load does not reroll the stored result.
        nhl94_world::SeasonState again;
        CHECK(nhl94_world::season_load(path, loaded.db, again, error));
        for (const nhl94_world::SeasonGame& game : again.games) {
            if (game.id == game_id && resolved) {
                CHECK_EQ(game.home_goals, resolved->home_goals);
                CHECK_EQ(game.away_goals, resolved->away_goals);
            }
        }
        std::remove(path.c_str());
    }

    // Playoff seeding: finish a short SHL season by simulation and check the first play-in pair.
    nhl94_world::SeasonState playoffs;
    CHECK(nhl94_world::season_create(loaded.db, "shl", "BIF", 5, playoffs, error));
    int guard = 0;
    while (playoffs.phase == "regular" && guard < 500) {
        const int index = nhl94_world::season_next_game(playoffs);
        CHECK(index >= 0);
        if (index < 0) {
            break;
        }
        CHECK(nhl94_world::season_sim_game(loaded.db, playoffs,
                                           playoffs.games[static_cast<std::size_t>(index)].id, "", error));
        ++guard;
    }
    CHECK_EQ(playoffs.phase, std::string("playoffs"));
    const auto table = nhl94_world::season_standings(loaded.db, playoffs);
    CHECK(table.size() == 14);
    bool saw_playin = false;
    for (const nhl94_world::SeasonSeries& series : playoffs.series) {
        if (series.round == "Play-in") {
            saw_playin = true;
            const bool seven_ten = (series.high_seed == 7 && series.low_seed == 10) ||
                                   (series.high_seed == 8 && series.low_seed == 9);
            CHECK(seven_ten);
        }
    }
    CHECK(saw_playin);

    // v1 control: the chosen club is Player and every other club is Computer.
    // Each finished game stores the resolved control used for that game.
    {
        nhl94_world::SeasonState control;
        CHECK(nhl94_world::season_create(loaded.db, "nhl", "ANA", 3, control, error));
        CHECK_EQ(control.version, 2);
        CHECK_EQ(nhl94_world::season_player_team(control), std::string("ANA"));
        CHECK(control.controls.size() == 32);
        int players = 0;
        int computers = 0;
        for (const nhl94_world::SeasonTeamControl& row : control.controls) {
            if (row.control == nhl94_world::SeasonControl::Player) {
                ++players;
                CHECK_EQ(row.abbrev, std::string("ANA"));
            } else if (row.control == nhl94_world::SeasonControl::Computer) {
                ++computers;
            }
        }
        CHECK_EQ(players, 1);
        CHECK_EQ(computers, 31);
        const int cpu = nhl94_world::season_next_game(control);
        CHECK(cpu >= 0);
        if (cpu >= 0 && !nhl94_world::season_human_in_game(control, cpu)) {
            const int cpu_id = control.games[static_cast<std::size_t>(cpu)].id;
            CHECK(nhl94_world::season_sim_game(loaded.db, control, cpu_id, "", error));
            CHECK_EQ(control.games[static_cast<std::size_t>(cpu)].resolved_control,
                     nhl94_world::SeasonControl::Computer);
            CHECK_EQ(control.games[static_cast<std::size_t>(cpu)].home_control,
                     nhl94_world::SeasonControl::Computer);
            CHECK_EQ(control.games[static_cast<std::size_t>(cpu)].away_control,
                     nhl94_world::SeasonControl::Computer);
        }
        CHECK(nhl94_world::season_sim_to_user_game(loaded.db, control, "", error));
        const int human = nhl94_world::season_next_game(control);
        CHECK(human >= 0);
        if (human >= 0) {
            const nhl94_world::SeasonGame& next = control.games[static_cast<std::size_t>(human)];
            const int human_id = next.id;
            const bool ana_home = next.home == "ANA";
            CHECK(nhl94_world::season_begin_played_game(control, human_id, "1p", "", error));
            CHECK(nhl94_world::season_finish_played_game(loaded.db, control, human_id, 2, 1, 20, 18, "",
                                                         error));
            const nhl94_world::SeasonGame& played = control.games[static_cast<std::size_t>(human)];
            CHECK_EQ(played.active_team, std::string("ANA"));
            CHECK_EQ(played.resolved_control, nhl94_world::SeasonControl::Player);
            CHECK_EQ(ana_home ? played.home_control : played.away_control,
                     nhl94_world::SeasonControl::Player);
            CHECK_EQ(ana_home ? played.away_control : played.home_control,
                     nhl94_world::SeasonControl::Computer);
            CHECK(nhl94_world::season_sim_to_user_game(loaded.db, control, "", error));
            const int sim_index = nhl94_world::season_next_game(control);
            CHECK(sim_index >= 0);
            if (sim_index >= 0) {
                const int sim_id = control.games[static_cast<std::size_t>(sim_index)].id;
                CHECK(nhl94_world::season_sim_game(loaded.db, control, sim_id, "", error));
                CHECK_EQ(control.games[static_cast<std::size_t>(sim_index)].resolved_control,
                         nhl94_world::SeasonControl::Simulated);
            }
        }
        const std::string control_path = "season_test_control.json";
        CHECK(nhl94_world::season_save(control_path, control, error));
        nhl94_world::SeasonState loaded_control;
        CHECK(nhl94_world::season_read(control_path, loaded_control, error));
        CHECK_EQ(nhl94_world::season_player_team(loaded_control), std::string("ANA"));
        CHECK_EQ(nhl94_world::season_team_control(loaded_control, "BOS"),
                 nhl94_world::SeasonControl::Computer);
        std::remove(control_path.c_str());

        // An older save that only names one club migrates to Player / Computer.
        const std::string legacy_path = "season_test_legacy.json";
        {
            std::ofstream out(legacy_path);
            out << "{\n  \"version\": 1,\n  \"seed\": \"3\",\n  \"league\": \"nhl\",\n"
                   "  \"team\": \"ANA\",\n  \"phase\": \"preseason\",\n  \"trophy\": \"Stanley Cup\",\n"
                   "  \"champion\": \"\",\n  \"last_choice\": \"1p\",\n  \"in_progress_id\": -1,\n"
                   "  \"in_progress_choice\": \"\",\n  \"next_series_id\": 1,\n  \"games\": [\n"
                   "    {\"id\": 0, \"phase\": \"preseason\", \"round\": \"\", \"home\": \"ANA\", "
                   "\"away\": \"BOS\", \"series\": -1, \"n\": 0, \"counts\": false, \"tie\": false, "
                   "\"done\": false, \"hg\": 0, \"ag\": 0, \"hs\": 0, \"as\": 0, \"ot\": false, "
                   "\"so\": false, \"by\": \"\", \"box\": \"\"}\n  ],\n  \"series\": []\n}\n";
        }
        nhl94_world::SeasonState legacy;
        CHECK(nhl94_world::season_read(legacy_path, legacy, error));
        CHECK_EQ(nhl94_world::season_player_team(legacy), std::string("ANA"));
        CHECK_EQ(nhl94_world::season_team_control(legacy, "ANA"), nhl94_world::SeasonControl::Player);
        CHECK_EQ(nhl94_world::season_team_control(legacy, "BOS"), nhl94_world::SeasonControl::Computer);
        std::remove(legacy_path.c_str());
    }

    // A user game can be 2 Players one night and simulated the next. The last
    // choice is the default stored for the following game.
    nhl94_world::SeasonState choices;
    CHECK(nhl94_world::season_create(loaded.db, "shl", "BIF", 21, choices, error));
    CHECK_EQ(choices.last_choice, std::string("1p"));
    CHECK(nhl94_world::season_sim_to_user_game(loaded.db, choices, "", error));
    CHECK_EQ(choices.last_choice, std::string("1p"));
    const int choice_index = nhl94_world::season_next_game(choices);
    CHECK(choice_index >= 0);
    if (choice_index >= 0) {
        const int game_id = choices.games[static_cast<std::size_t>(choice_index)].id;
        CHECK(nhl94_world::season_begin_played_game(choices, game_id, "2p", "", error));
        CHECK_EQ(choices.last_choice, std::string("2p"));
        CHECK(nhl94_world::season_finish_played_game(loaded.db, choices, game_id, 3, 2, 28, 24, "",
                                                     error));
        CHECK_EQ(choices.games[static_cast<std::size_t>(choice_index)].decided_by, std::string("2p"));
        CHECK_EQ(choices.last_choice, std::string("2p"));
        CHECK(nhl94_world::season_sim_to_user_game(loaded.db, choices, "", error));
        CHECK_EQ(choices.last_choice, std::string("2p"));
        const int next_user = nhl94_world::season_next_game(choices);
        CHECK(next_user >= 0);
        if (next_user >= 0) {
            const int sim_id = choices.games[static_cast<std::size_t>(next_user)].id;
            CHECK(nhl94_world::season_sim_game(loaded.db, choices, sim_id, "", error));
            CHECK_EQ(choices.games[static_cast<std::size_t>(next_user)].decided_by, std::string("sim"));
            CHECK_EQ(choices.last_choice, std::string("sim"));
        }
    }

    std::remove(path_a.c_str());
    std::remove(path_b.c_str());
}
