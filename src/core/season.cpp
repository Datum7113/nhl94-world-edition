#include "nhl94_world/season.hpp"

#include "json.hpp"
#include "nhl94_world/match_setup.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <map>
#include <sstream>

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <io.h>
#include <windows.h>
#else
#include <unistd.h>
#endif

namespace nhl94_world {
namespace {

const SeasonRules kRules[] = {
    {"nhl", 82, 4, false, true, "Stanley Cup",
     "Generated 82-game schedule: two home-and-away meetings with every club, then extra division and conference games. Not the official 2025-26 calendar."},
    {"shl", 52, 0, true, true, "Le Mat Trophy",
     "Generated 52-game schedule: each club plays every other club four times. SHL has no regular preseason slate in this mode."},
    {"nl", 52, 0, true, true, "Swiss Championship",
     "Generated 52-game schedule: each club plays every other club four times. No regular preseason slate."},
    {"liiga", 60, 0, true, true, "Kanada-malja",
     "Generated 60-game schedule: each club plays every other club four times. No regular preseason slate."},
    {"del", 52, 0, true, true, "DEL Championship",
     "Generated 52-game schedule: each club plays every other club four times. No regular preseason slate."},
    {"extraliga", 52, 0, true, true, "Masaryk Cup",
     "Generated 52-game schedule: each club plays every other club four times. No regular preseason slate."},
    {"khl", 68, 0, false, true, "Gagarin Cup",
     "Generated 68-game schedule: each club plays every other club twice, then extra conference games. Not the official 2025-26 calendar. No regular preseason slate."},
};

struct Rng {
    std::uint64_t state;
    explicit Rng(std::uint64_t seed) : state(seed ? seed : 0x9E3779B97F4A7C15ULL) {}
    std::uint64_t next() {
        state += 0x9E3779B97F4A7C15ULL;
        std::uint64_t z = state;
        z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ULL;
        z = (z ^ (z >> 27)) * 0x94D049BB133111EBULL;
        return z ^ (z >> 31);
    }
    int range(int n) {
        if (n <= 1) {
            return 0;
        }
        return static_cast<int>(next() % static_cast<std::uint64_t>(n));
    }
    double unit() {
        return static_cast<double>(next() >> 11) * (1.0 / 9007199254740992.0);
    }
};

std::string upper_ascii(std::string text) {
    for (char& ch : text) {
        if (ch >= 'a' && ch <= 'z') {
            ch = static_cast<char>(ch - 'a' + 'A');
        }
    }
    return text;
}

std::string lower_ascii(std::string text) {
    for (char& ch : text) {
        if (ch >= 'A' && ch <= 'Z') {
            ch = static_cast<char>(ch - 'A' + 'a');
        }
    }
    return text;
}

const League* league_of(const WorldDatabase& db, const std::string& id) {
    return db.find_league(lower_ascii(id));
}

const Team* team_of(const WorldDatabase& db, const std::string& league_id, const std::string& abbrev) {
    return find_league_team(db, league_id, abbrev);
}

std::vector<std::string> club_list(const League& league) {
    std::vector<std::string> clubs;
    for (const Team& team : league.teams) {
        clubs.push_back(upper_ascii(team.abbrev));
    }
    return clubs;
}

// 2025-26 NHL divisions. The league JSON does not store division.
const char* nhl_division(const std::string& abbrev) {
    const std::string a = upper_ascii(abbrev);
    if (a == "BOS" || a == "BUF" || a == "DET" || a == "FLA" || a == "MTL" || a == "OTT" ||
        a == "TBL" || a == "TOR") {
        return "atlantic";
    }
    if (a == "CAR" || a == "CBJ" || a == "NJD" || a == "NYI" || a == "NYR" || a == "PHI" ||
        a == "PIT" || a == "WSH") {
        return "metro";
    }
    if (a == "CHI" || a == "COL" || a == "DAL" || a == "MIN" || a == "NSH" || a == "STL" ||
        a == "UTA" || a == "WPG") {
        return "central";
    }
    return "pacific";
}

const char* nhl_conference(const std::string& abbrev) {
    const char* div = nhl_division(abbrev);
    if (std::string(div) == "atlantic" || std::string(div) == "metro") {
        return "east";
    }
    return "west";
}

// 2025-26 KHL conferences. 11 clubs each.
bool khl_west(const std::string& abbrev) {
    const std::string a = upper_ascii(abbrev);
    return a == "LAD" || a == "SKA" || a == "SCH" || a == "SPR" || a == "TOR" || a == "CSK" ||
           a == "DMN" || a == "DYN" || a == "LOK" || a == "SEV" || a == "SHD";
}

double skater_offense(const Player& player) {
    const PlayerRatings& r = player.ratings;
    double value = r.speed + r.offensive_awareness + r.shot_power + r.shot_accuracy +
                   r.stick_handling + r.passing;
    if (player.stats && player.stats->games_played > 0) {
        value += std::min(6.0, player.stats->points * 4.0 / player.stats->games_played);
    }
    return value;
}

double team_attack(const Team& team) {
    double sum = 0.0;
    int n = 0;
    for (const Player& player : team.players) {
        if (is_goalie(player)) {
            continue;
        }
        sum += skater_offense(player);
        ++n;
    }
    return n ? sum / n : 12.0;
}

double team_defense(const Team& team) {
    double sum = 0.0;
    int n = 0;
    double goalie = 0.0;
    for (const Player& player : team.players) {
        if (is_goalie(player)) {
            double g = player.ratings.goalie_glove_left + player.ratings.goalie_glove_right +
                       player.ratings.goalie_stick_left + player.ratings.goalie_stick_right +
                       player.ratings.goalie_puck_control;
            if (player.stats && player.stats->save_pct > 0.0) {
                g += player.stats->save_pct * 20.0;
            }
            goalie = std::max(goalie, g);
            continue;
        }
        sum += player.ratings.defensive_awareness + player.ratings.checking;
        ++n;
    }
    const double defense = n ? sum / n : 6.0;
    return defense + (goalie > 0.0 ? goalie / 6.0 : 2.0);
}

int poisson(Rng& rng, double lambda) {
    if (lambda < 0.15) {
        lambda = 0.15;
    }
    if (lambda > 7.0) {
        lambda = 7.0;
    }
    const double limit = std::exp(-lambda);
    int k = 0;
    double p = 1.0;
    do {
        ++k;
        p *= rng.unit();
    } while (p > limit && k < 16);
    return k - 1;
}

void add_box(const Team& team, int goals, Rng& rng, std::string& box) {
    if (goals <= 0) {
        return;
    }
    std::vector<const Player*> skaters;
    std::vector<double> weight;
    for (const Player& player : team.players) {
        if (is_goalie(player)) {
            continue;
        }
        skaters.push_back(&player);
        double w = skater_offense(player) + 1.0;
        weight.push_back(w);
    }
    if (skaters.empty()) {
        return;
    }
    std::map<std::string, int> scored;
    std::map<std::string, int> assisted;
    for (int g = 0; g < goals; ++g) {
        double total = 0.0;
        for (double w : weight) {
            total += w;
        }
        double pick = rng.unit() * total;
        std::size_t who = 0;
        for (std::size_t i = 0; i < weight.size(); ++i) {
            pick -= weight[i];
            if (pick <= 0.0) {
                who = i;
                break;
            }
        }
        scored[skaters[who]->full_name] += 1;
        if (skaters.size() > 1 && rng.range(100) < 70) {
            std::size_t other = static_cast<std::size_t>(rng.range(static_cast<int>(skaters.size())));
            if (other == who) {
                other = (other + 1) % skaters.size();
            }
            assisted[skaters[other]->full_name] += 1;
        }
    }
    if (!box.empty()) {
        box += " | ";
    }
    box += upper_ascii(team.abbrev) + ":";
    bool first = true;
    for (const auto& item : scored) {
        box += first ? " " : ", ";
        first = false;
        box += item.first + " " + std::to_string(item.second);
        const auto assist = assisted.find(item.first);
        if (assist != assisted.end()) {
            box += "+" + std::to_string(assist->second);
        }
    }
}

struct SimOutcome {
    int home_goals = 0;
    int away_goals = 0;
    bool overtime = false;
    bool shootout = false;
    std::string box;
};

SimOutcome simulate_match(const Team& home, const Team& away, std::uint64_t seed, bool playoff,
                          bool allow_tie, bool shootout_ok) {
    Rng rng(seed);
    const double home_att = team_attack(home);
    const double away_att = team_attack(away);
    const double home_def = team_defense(home);
    const double away_def = team_defense(away);
    const double home_lambda = 2.7 * (home_att / std::max(8.0, away_def)) * 1.08;
    const double away_lambda = 2.7 * (away_att / std::max(8.0, home_def));
    SimOutcome out;
    out.home_goals = poisson(rng, home_lambda);
    out.away_goals = poisson(rng, away_lambda);
    if (out.home_goals == out.away_goals && !allow_tie) {
        out.overtime = true;
        const double home_edge = home_att + home_def + 1.5;
        const double away_edge = away_att + away_def;
        const bool home_wins_ot = rng.unit() < home_edge / (home_edge + away_edge);
        const bool decided_in_ot = playoff || !shootout_ok || rng.range(100) < 55;
        if (decided_in_ot) {
            if (home_wins_ot) {
                out.home_goals += 1;
            } else {
                out.away_goals += 1;
            }
        } else {
            out.shootout = true;
            if (home_wins_ot) {
                out.home_goals += 1;
            } else {
                out.away_goals += 1;
            }
        }
    }
    add_box(home, out.home_goals, rng, out.box);
    add_box(away, out.away_goals, rng, out.box);
    return out;
}

void apply_outcome(SeasonGame& game, const SimOutcome& outcome, const std::string& decided_by) {
    game.done = true;
    game.home_goals = outcome.home_goals;
    game.away_goals = outcome.away_goals;
    game.overtime = outcome.overtime;
    game.shootout = outcome.shootout;
    game.decided_by = decided_by;
    game.box = outcome.box;
}

bool human_control(SeasonControl control) {
    return control == SeasonControl::Player || control == SeasonControl::Coach;
}

void ensure_control(SeasonState& state, const std::string& abbrev, SeasonControl control) {
    const std::string club = upper_ascii(abbrev);
    if (club.empty()) {
        return;
    }
    for (SeasonTeamControl& row : state.controls) {
        if (row.abbrev == club) {
            return;
        }
    }
    SeasonTeamControl row;
    row.abbrev = club;
    row.control = control;
    state.controls.push_back(row);
}

void fill_missing_controls(SeasonState& state, const std::string& player_team) {
    const std::string player = upper_ascii(player_team);
    if (!player.empty()) {
        bool found = false;
        for (SeasonTeamControl& row : state.controls) {
            if (row.abbrev == player) {
                row.control = SeasonControl::Player;
                found = true;
            }
        }
        if (!found) {
            SeasonTeamControl row;
            row.abbrev = player;
            row.control = SeasonControl::Player;
            state.controls.push_back(row);
        }
    }
    for (const SeasonGame& game : state.games) {
        ensure_control(state, game.home, SeasonControl::Computer);
        ensure_control(state, game.away, SeasonControl::Computer);
    }
}

// Resolve the controls used for one game. A later Tecmo-style season can
// pass the club Player 1 chose when both sides are Player or Coach. The
// other human club is Computer-controlled for that game only.
void resolve_game_control(const SeasonState& state, SeasonGame& game, bool played,
                          const std::string& preferred_active) {
    const SeasonControl home = season_team_control(state, game.home);
    const SeasonControl away = season_team_control(state, game.away);
    const bool home_human = human_control(home);
    const bool away_human = human_control(away);
    game.active_team.clear();
    if (!played && (home_human || away_human)) {
        game.home_control = SeasonControl::Simulated;
        game.away_control = SeasonControl::Simulated;
        game.resolved_control = SeasonControl::Simulated;
        return;
    }
    if (home_human && away_human) {
        std::string active = upper_ascii(preferred_active);
        if (active != game.home && active != game.away) {
            active = game.home;
        }
        game.active_team = active;
        if (active == game.home) {
            game.home_control = home;
            game.away_control = SeasonControl::Computer;
            game.resolved_control = home;
        } else {
            game.home_control = SeasonControl::Computer;
            game.away_control = away;
            game.resolved_control = away;
        }
        return;
    }
    if (home_human) {
        game.active_team = game.home;
        game.home_control = home;
        game.away_control = away == SeasonControl::Simulated ? SeasonControl::Simulated
                                                             : SeasonControl::Computer;
        game.resolved_control = played ? home : SeasonControl::Simulated;
        return;
    }
    if (away_human) {
        game.active_team = game.away;
        game.away_control = away;
        game.home_control = home == SeasonControl::Simulated ? SeasonControl::Simulated
                                                             : SeasonControl::Computer;
        game.resolved_control = played ? away : SeasonControl::Simulated;
        return;
    }
    game.home_control = home;
    game.away_control = away;
    game.resolved_control =
        (home == SeasonControl::Simulated || away == SeasonControl::Simulated) ? SeasonControl::Simulated
                                                                              : SeasonControl::Computer;
}

SeasonGame* find_game(SeasonState& state, int game_id) {
    for (SeasonGame& game : state.games) {
        if (game.id == game_id) {
            return &game;
        }
    }
    return nullptr;
}

int next_game_id(const SeasonState& state) {
    int id = 0;
    for (const SeasonGame& game : state.games) {
        id = std::max(id, game.id + 1);
    }
    return id;
}

void add_game(SeasonState& state, const std::string& phase, const std::string& round,
              const std::string& home, const std::string& away, bool counts, bool allow_tie,
              int series_id, int game_in_series) {
    SeasonGame game;
    game.id = next_game_id(state);
    game.phase = phase;
    game.round = round;
    game.home = home;
    game.away = away;
    game.counts_in_standings = counts;
    game.allow_tie = allow_tie;
    game.series_id = series_id;
    game.game_in_series = game_in_series;
    state.games.push_back(game);
}

// Circle-method round robin. Each pair of rounds swaps home ice.
void add_round_robins(SeasonState& state, const std::vector<std::string>& clubs, int times,
                      const std::string& phase, bool counts) {
    const int n = static_cast<int>(clubs.size());
    if (n < 2) {
        return;
    }
    std::vector<std::string> ring = clubs;
    const bool odd = (n % 2) == 1;
    if (odd) {
        ring.push_back("");
    }
    const int m = static_cast<int>(ring.size());
    for (int cycle = 0; cycle < times; ++cycle) {
        std::vector<std::string> order = ring;
        for (int round = 0; round < m - 1; ++round) {
            for (int i = 0; i < m / 2; ++i) {
                const std::string& a = order[static_cast<std::size_t>(i)];
                const std::string& b = order[static_cast<std::size_t>(m - 1 - i)];
                if (a.empty() || b.empty()) {
                    continue;
                }
                const bool flip = ((cycle + round) % 2) == 1;
                add_game(state, phase, "", flip ? b : a, flip ? a : b, counts, false, -1, 0);
            }
            const std::string last = order.back();
            for (int i = m - 1; i > 1; --i) {
                order[static_cast<std::size_t>(i)] = order[static_cast<std::size_t>(i - 1)];
            }
            order[1] = last;
        }
    }
}

int games_played_by(const SeasonState& state, const std::string& club, const std::string& phase) {
    int n = 0;
    for (const SeasonGame& game : state.games) {
        if (game.phase == phase && (game.home == club || game.away == club)) {
            ++n;
        }
    }
    return n;
}

void add_extra_games(SeasonState& state, const std::vector<std::string>& clubs, int target,
                     const std::string& phase, bool counts,
                     bool (*same_group)(const std::string&, const std::string&)) {
    bool progressed = true;
    while (progressed) {
        progressed = false;
        for (std::size_t i = 0; i < clubs.size(); ++i) {
            if (games_played_by(state, clubs[i], phase) >= target) {
                continue;
            }
            for (std::size_t j = i + 1; j < clubs.size(); ++j) {
                if (games_played_by(state, clubs[j], phase) >= target) {
                    continue;
                }
                if (same_group && !same_group(clubs[i], clubs[j])) {
                    continue;
                }
                const bool home_i =
                    games_played_by(state, clubs[i], phase) <= games_played_by(state, clubs[j], phase);
                add_game(state, phase, "", home_i ? clubs[i] : clubs[j], home_i ? clubs[j] : clubs[i],
                         counts, false, -1, 0);
                progressed = true;
                break;
            }
        }
    }
    // If a group filter left clubs short, fill with any opponent.
    if (same_group) {
        add_extra_games(state, clubs, target, phase, counts, nullptr);
    }
}

bool same_nhl_division(const std::string& a, const std::string& b) {
    return std::string(nhl_division(a)) == nhl_division(b);
}

bool same_nhl_conference(const std::string& a, const std::string& b) {
    return std::string(nhl_conference(a)) == nhl_conference(b);
}

bool same_khl_conference(const std::string& a, const std::string& b) {
    return khl_west(a) == khl_west(b);
}

void build_schedule(SeasonState& state, const League& league) {
    const SeasonRules& rules = season_rules(league.id);
    const std::vector<std::string> clubs = club_list(league);
    if (rules.preseason_games > 0) {
        // One home-and-away style preseason is not required. Pair clubs until
        // each has the preseason count, using the season seed only for order.
        Rng rng(state.seed ^ 0xA5A5A5A5ULL);
        std::vector<std::string> order = clubs;
        for (int i = static_cast<int>(order.size()) - 1; i > 0; --i) {
            const int j = rng.range(i + 1);
            std::swap(order[static_cast<std::size_t>(i)], order[static_cast<std::size_t>(j)]);
        }
        add_extra_games(state, order, rules.preseason_games, "preseason", false, nullptr);
        state.phase = "preseason";
    } else {
        state.phase = "regular";
    }

    const int n = static_cast<int>(clubs.size());
    if (league.id == "nhl") {
        add_round_robins(state, clubs, 2, "regular", true);
        add_extra_games(state, clubs, 82, "regular", true, same_nhl_division);
        add_extra_games(state, clubs, 82, "regular", true, same_nhl_conference);
    } else if (league.id == "khl") {
        add_round_robins(state, clubs, 2, "regular", true);
        add_extra_games(state, clubs, 68, "regular", true, same_khl_conference);
    } else if (n > 1 && rules.games_per_team % (n - 1) == 0) {
        add_round_robins(state, clubs, rules.games_per_team / (n - 1), "regular", true);
    } else {
        add_round_robins(state, clubs, 2, "regular", true);
        add_extra_games(state, clubs, rules.games_per_team, "regular", true, nullptr);
    }
}

bool phase_complete(const SeasonState& state, const std::string& phase) {
    bool any = false;
    for (const SeasonGame& game : state.games) {
        if (game.phase != phase) {
            continue;
        }
        any = true;
        if (!game.done) {
            return false;
        }
    }
    return any;
}

int standing_index(const std::vector<SeasonStanding>& rows, const std::string& abbrev) {
    for (std::size_t i = 0; i < rows.size(); ++i) {
        if (rows[i].abbrev == abbrev) {
            return static_cast<int>(i);
        }
    }
    return -1;
}

int head_to_head_points(const SeasonState& state, const std::string& a, const std::string& b,
                        bool three_point) {
    int pts = 0;
    for (const SeasonGame& game : state.games) {
        if (!game.done || !game.counts_in_standings) {
            continue;
        }
        const bool ab = game.home == a && game.away == b;
        const bool ba = game.home == b && game.away == a;
        if (!ab && !ba) {
            continue;
        }
        const bool a_home = ab;
        const int ag = a_home ? game.home_goals : game.away_goals;
        const int bg = a_home ? game.away_goals : game.home_goals;
        if (ag == bg) {
            pts += 1;
        } else if (ag > bg) {
            pts += three_point && !game.overtime && !game.shootout ? 3 : 2;
        } else if (game.overtime || game.shootout) {
            pts += 1;
        }
    }
    return pts;
}

void sort_standings(const SeasonState& state, std::vector<SeasonStanding>& rows, bool three_point) {
    std::sort(rows.begin(), rows.end(), [&](const SeasonStanding& a, const SeasonStanding& b) {
        if (a.pts != b.pts) {
            return a.pts > b.pts;
        }
        if (!three_point && a.reg_wins != b.reg_wins) {
            return a.reg_wins > b.reg_wins;
        }
        if (!three_point && a.row != b.row) {
            return a.row > b.row;
        }
        if (a.wins != b.wins) {
            return a.wins > b.wins;
        }
        if (three_point && a.reg_wins != b.reg_wins) {
            return a.reg_wins > b.reg_wins;
        }
        const int h2h_a = head_to_head_points(state, a.abbrev, b.abbrev, three_point);
        const int h2h_b = head_to_head_points(state, b.abbrev, a.abbrev, three_point);
        if (h2h_a != h2h_b) {
            return h2h_a > h2h_b;
        }
        const int diff_a = a.gf - a.ga;
        const int diff_b = b.gf - b.ga;
        if (diff_a != diff_b) {
            return diff_a > diff_b;
        }
        if (a.gf != b.gf) {
            return a.gf > b.gf;
        }
        return a.abbrev < b.abbrev;
    });
}

std::vector<SeasonStanding> standings_for(const WorldDatabase& db, const SeasonState& state) {
    std::vector<SeasonStanding> rows;
    const League* league = league_of(db, state.league_id);
    if (!league) {
        return rows;
    }
    const bool three = season_rules(state.league_id).three_point;
    for (const Team& team : league->teams) {
        SeasonStanding row;
        row.abbrev = upper_ascii(team.abbrev);
        rows.push_back(row);
    }
    for (const SeasonGame& game : state.games) {
        if (!game.done || !game.counts_in_standings) {
            continue;
        }
        const int hi = standing_index(rows, game.home);
        const int ai = standing_index(rows, game.away);
        if (hi < 0 || ai < 0) {
            continue;
        }
        SeasonStanding& home = rows[static_cast<std::size_t>(hi)];
        SeasonStanding& away = rows[static_cast<std::size_t>(ai)];
        home.gp += 1;
        away.gp += 1;
        home.gf += game.home_goals;
        home.ga += game.away_goals;
        away.gf += game.away_goals;
        away.ga += game.home_goals;
        if (game.home_goals == game.away_goals) {
            home.ties += 1;
            away.ties += 1;
            home.pts += 1;
            away.pts += 1;
            continue;
        }
        SeasonStanding& winner = game.home_goals > game.away_goals ? home : away;
        SeasonStanding& loser = game.home_goals > game.away_goals ? away : home;
        winner.wins += 1;
        if (game.shootout) {
            winner.so_wins += 1;
        } else if (game.overtime) {
            winner.ot_wins += 1;
            winner.row += 1;
        } else {
            winner.reg_wins += 1;
            winner.row += 1;
        }
        if (game.overtime || game.shootout) {
            loser.otl += 1;
            loser.pts += 1;
            winner.pts += three ? 2 : 2;
        } else {
            loser.losses += 1;
            winner.pts += three ? 3 : 2;
        }
    }
    sort_standings(state, rows, three);
    return rows;
}

int seed_of(const std::vector<SeasonStanding>& rows, const std::string& abbrev) {
    const int index = standing_index(rows, abbrev);
    return index < 0 ? 99 : index + 1;
}

SeasonSeries* find_series(SeasonState& state, int id) {
    for (SeasonSeries& series : state.series) {
        if (series.id == id) {
            return &series;
        }
    }
    return nullptr;
}

bool series_games_done(const SeasonState& state, int series_id) {
    for (const SeasonGame& game : state.games) {
        if (game.series_id == series_id && !game.done) {
            return false;
        }
    }
    return true;
}

// Higher seed hosts games 1, 2, 5, and 7. SHL's best-of-three opens at the lower seed.
bool high_hosts(const SeasonSeries& series, int game_number) {
    if (series.best_of == 3 && series.round == "Play-in") {
        return game_number != 1;
    }
    if (series.aggregate) {
        // Better regular-season club is away in game 1 and home in game 2.
        return game_number == 2;
    }
    return game_number == 1 || game_number == 2 || game_number == 5 || game_number == 7;
}

void schedule_series_game(SeasonState& state, SeasonSeries& series) {
    if (series.done) {
        return;
    }
    int played = 0;
    for (const SeasonGame& game : state.games) {
        if (game.series_id == series.id) {
            if (!game.done) {
                return;
            }
            ++played;
        }
    }
    if (series.aggregate) {
        if (played >= 2) {
            return;
        }
    } else {
        const int need = series.best_of / 2 + 1;
        if (series.wins_high >= need || series.wins_low >= need) {
            return;
        }
    }
    const int game_number = played + 1;
    const bool high_home = high_hosts(series, game_number);
    const bool allow_tie = series.aggregate && game_number == 1;
    const std::string phase = series.aggregate ? "playin" : "playoff";
    add_game(state, phase, series.round, high_home ? series.high : series.low,
             high_home ? series.low : series.high, false, allow_tie, series.id, game_number);
}

SeasonSeries make_series(SeasonState& state, const std::string& round, const std::string& a,
                         const std::string& b, int seed_a, int seed_b, int best_of, bool aggregate) {
    SeasonSeries series;
    series.id = state.next_series_id++;
    series.round = round;
    series.best_of = best_of;
    series.aggregate = aggregate;
    if (seed_a <= seed_b) {
        series.high = a;
        series.low = b;
        series.high_seed = seed_a;
        series.low_seed = seed_b;
    } else {
        series.high = b;
        series.low = a;
        series.high_seed = seed_b;
        series.low_seed = seed_a;
    }
    return series;
}

void open_series(SeasonState& state, const SeasonSeries& series) {
    state.series.push_back(series);
    schedule_series_game(state, state.series.back());
}

std::vector<std::string> ranked_abbrevs(const std::vector<SeasonStanding>& rows) {
    std::vector<std::string> out;
    for (const SeasonStanding& row : rows) {
        out.push_back(row.abbrev);
    }
    return out;
}

void start_nhl_playoffs(SeasonState& state, const std::vector<SeasonStanding>& rows) {
    auto division_order = [&](const char* division) {
        std::vector<std::string> out;
        for (const SeasonStanding& row : rows) {
            if (std::string(nhl_division(row.abbrev)) == division) {
                out.push_back(row.abbrev);
            }
        }
        return out;
    };
    auto conference_wild = [&](const char* conference, const std::vector<std::string>& taken) {
        std::vector<std::string> wild;
        for (const SeasonStanding& row : rows) {
            if (std::string(nhl_conference(row.abbrev)) != conference) {
                continue;
            }
            if (std::find(taken.begin(), taken.end(), row.abbrev) != taken.end()) {
                continue;
            }
            wild.push_back(row.abbrev);
            if (wild.size() == 2) {
                break;
            }
        }
        return wild;
    };
    auto open_conference = [&](const char* conference, const char* div_a, const char* div_b) {
        const std::vector<std::string> a = division_order(div_a);
        const std::vector<std::string> b = division_order(div_b);
        std::vector<std::string> taken;
        for (int i = 0; i < 3 && i < static_cast<int>(a.size()); ++i) {
            taken.push_back(a[static_cast<std::size_t>(i)]);
        }
        for (int i = 0; i < 3 && i < static_cast<int>(b.size()); ++i) {
            taken.push_back(b[static_cast<std::size_t>(i)]);
        }
        const std::vector<std::string> wild = conference_wild(conference, taken);
        if (a.size() < 3 || b.size() < 3 || wild.size() < 2) {
            return;
        }
        const int seed_a = seed_of(rows, a[0]);
        const int seed_b = seed_of(rows, b[0]);
        const std::string& better = seed_a <= seed_b ? a[0] : b[0];
        const std::string& other = seed_a <= seed_b ? b[0] : a[0];
        const std::vector<std::string>& better_div = seed_a <= seed_b ? a : b;
        const std::vector<std::string>& other_div = seed_a <= seed_b ? b : a;
        open_series(state, make_series(state, "First round", better, wild[1], seed_of(rows, better),
                                       seed_of(rows, wild[1]), 7, false));
        open_series(state, make_series(state, "First round", better_div[1], better_div[2],
                                       seed_of(rows, better_div[1]), seed_of(rows, better_div[2]), 7,
                                       false));
        open_series(state, make_series(state, "First round", other, wild[0], seed_of(rows, other),
                                       seed_of(rows, wild[0]), 7, false));
        open_series(state, make_series(state, "First round", other_div[1], other_div[2],
                                       seed_of(rows, other_div[1]), seed_of(rows, other_div[2]), 7,
                                       false));
    };
    open_conference("east", "atlantic", "metro");
    open_conference("west", "central", "pacific");
    state.phase = "playoffs";
}

void start_khl_playoffs(SeasonState& state, const std::vector<SeasonStanding>& rows) {
    std::vector<std::string> west;
    std::vector<std::string> east;
    for (const SeasonStanding& row : rows) {
        if (khl_west(row.abbrev)) {
            west.push_back(row.abbrev);
        } else {
            east.push_back(row.abbrev);
        }
    }
    for (int i = 0; i < 4; ++i) {
        if (static_cast<int>(west.size()) > 7 - i) {
            open_series(state, make_series(state, "Conference quarterfinal", west[static_cast<std::size_t>(i)],
                                           west[static_cast<std::size_t>(7 - i)], i + 1, 8 - i, 7, false));
        }
        if (static_cast<int>(east.size()) > 7 - i) {
            open_series(state, make_series(state, "Conference quarterfinal", east[static_cast<std::size_t>(i)],
                                           east[static_cast<std::size_t>(7 - i)], i + 1, 8 - i, 7, false));
        }
    }
    state.phase = "playoffs";
}

void start_seeded_round(SeasonState& state, const std::string& round,
                        const std::vector<std::string>& seeds, int best_of) {
    const int n = static_cast<int>(seeds.size());
    for (int i = 0; i < n / 2; ++i) {
        open_series(state, make_series(state, round, seeds[static_cast<std::size_t>(i)],
                                       seeds[static_cast<std::size_t>(n - 1 - i)], i + 1, n - i,
                                       best_of, false));
    }
}

void start_playoffs(const WorldDatabase& db, SeasonState& state) {
    const std::vector<SeasonStanding> rows = standings_for(db, state);
    const std::vector<std::string> rank = ranked_abbrevs(rows);
    const std::string& league = state.league_id;
    if (league == "nhl") {
        start_nhl_playoffs(state, rows);
        return;
    }
    if (league == "khl") {
        start_khl_playoffs(state, rows);
        return;
    }
    if (league == "nl") {
        if (rank.size() >= 10) {
            open_series(state, make_series(state, "Play-in", rank[6], rank[7], 7, 8, 2, true));
            open_series(state, make_series(state, "Play-in", rank[8], rank[9], 9, 10, 2, true));
        }
        state.phase = "playin";
        return;
    }
    if (league == "shl" || league == "del") {
        if (rank.size() >= 10) {
            open_series(state, make_series(state, "Play-in", rank[6], rank[9], 7, 10, 3, false));
            open_series(state, make_series(state, "Play-in", rank[7], rank[8], 8, 9, 3, false));
        }
        state.phase = "playoffs";
        return;
    }
    if (league == "liiga" || league == "extraliga") {
        const int best_of = league == "liiga" ? 5 : 5;
        if (rank.size() >= 12) {
            for (int i = 0; i < 4; ++i) {
                open_series(state, make_series(state, "Preliminary", rank[static_cast<std::size_t>(4 + i)],
                                               rank[static_cast<std::size_t>(11 - i)], 5 + i, 12 - i,
                                               best_of, false));
            }
        }
        state.phase = "playoffs";
        return;
    }
}

bool round_finished(const SeasonState& state, const std::string& round) {
    bool any = false;
    for (const SeasonSeries& series : state.series) {
        if (series.round != round) {
            continue;
        }
        any = true;
        if (!series.done) {
            return false;
        }
    }
    return any;
}

std::vector<std::string> round_winners(const SeasonState& state, const std::string& round) {
    std::vector<std::string> winners;
    for (const SeasonSeries& series : state.series) {
        if (series.round == round && series.done) {
            winners.push_back(series.winner);
        }
    }
    return winners;
}

void sort_by_seed(std::vector<std::string>& clubs, const std::vector<SeasonStanding>& rows) {
    std::sort(clubs.begin(), clubs.end(), [&](const std::string& a, const std::string& b) {
        return seed_of(rows, a) < seed_of(rows, b);
    });
}

void advance_playoffs(const WorldDatabase& db, SeasonState& state) {
    if (state.phase != "playoffs" && state.phase != "playin") {
        return;
    }
    for (SeasonSeries& series : state.series) {
        if (!series.done) {
            schedule_series_game(state, series);
        }
    }
    const std::vector<SeasonStanding> rows = standings_for(db, state);
    const std::string& league = state.league_id;

    if (league == "nl" && state.phase == "playin" && round_finished(state, "Play-in")) {
        // Phase 2 opens only after both phase-1 ties finish, and only once.
        bool phase2 = false;
        for (const SeasonSeries& series : state.series) {
            if (series.round == "Play-in phase 2") {
                phase2 = true;
            }
        }
        if (!phase2) {
            std::string winner_78;
            std::string loser_78;
            std::string winner_910;
            for (const SeasonSeries& series : state.series) {
                if (series.round != "Play-in") {
                    continue;
                }
                if (series.high_seed == 7 || series.low_seed == 7) {
                    winner_78 = series.winner;
                    loser_78 = series.winner == series.high ? series.low : series.high;
                } else {
                    winner_910 = series.winner;
                }
            }
            if (!winner_78.empty() && !loser_78.empty() && !winner_910.empty()) {
                open_series(state, make_series(state, "Play-in phase 2", loser_78, winner_910,
                                               seed_of(rows, loser_78), seed_of(rows, winner_910), 2,
                                               true));
            }
            return;
        }
    }
    if (league == "nl" && state.phase == "playin" && round_finished(state, "Play-in phase 2")) {
        std::vector<std::string> qualified;
        const std::vector<std::string> rank = ranked_abbrevs(rows);
        for (int i = 0; i < 6 && i < static_cast<int>(rank.size()); ++i) {
            qualified.push_back(rank[static_cast<std::size_t>(i)]);
        }
        for (const SeasonSeries& series : state.series) {
            if ((series.round == "Play-in" || series.round == "Play-in phase 2") && series.done) {
                // 7 vs 8 winner always qualifies. Phase 2 winner qualifies.
                // 9 vs 10 winner qualifies only by winning phase 2, handled below.
                if (series.round == "Play-in phase 2") {
                    qualified.push_back(series.winner);
                } else if (series.high_seed == 7 || series.low_seed == 7) {
                    qualified.push_back(series.winner);
                }
            }
        }
        sort_by_seed(qualified, rows);
        if (qualified.size() == 8) {
            start_seeded_round(state, "Quarterfinal", qualified, 7);
            state.phase = "playoffs";
        }
        return;
    }

    if ((league == "shl" || league == "del") && round_finished(state, "Play-in")) {
        bool opened = false;
        for (const SeasonSeries& series : state.series) {
            if (series.round == "Quarterfinal") {
                opened = true;
            }
        }
        if (!opened) {
            std::vector<std::string> field;
            const std::vector<std::string> rank = ranked_abbrevs(rows);
            for (int i = 0; i < 6 && i < static_cast<int>(rank.size()); ++i) {
                field.push_back(rank[static_cast<std::size_t>(i)]);
            }
            for (const std::string& winner : round_winners(state, "Play-in")) {
                field.push_back(winner);
            }
            sort_by_seed(field, rows);
            if (field.size() == 8) {
                if (league == "shl") {
                    // SHL quarterfinal: 1 vs lowest remaining, 2 vs the other play-in winner,
                    // 3 vs 6, 4 vs 5.
                    open_series(state, make_series(state, "Quarterfinal", field[0], field[7],
                                                   seed_of(rows, field[0]), seed_of(rows, field[7]), 7,
                                                   false));
                    open_series(state, make_series(state, "Quarterfinal", field[1], field[6],
                                                   seed_of(rows, field[1]), seed_of(rows, field[6]), 7,
                                                   false));
                    open_series(state, make_series(state, "Quarterfinal", field[2], field[5],
                                                   seed_of(rows, field[2]), seed_of(rows, field[5]), 7,
                                                   false));
                    open_series(state, make_series(state, "Quarterfinal", field[3], field[4],
                                                   seed_of(rows, field[3]), seed_of(rows, field[4]), 7,
                                                   false));
                } else {
                    start_seeded_round(state, "Quarterfinal", field, 7);
                }
            }
        }
    }

    if ((league == "liiga" || league == "extraliga") && round_finished(state, "Preliminary")) {
        bool opened = false;
        for (const SeasonSeries& series : state.series) {
            if (series.round == "Quarterfinal") {
                opened = true;
            }
        }
        if (!opened) {
            std::vector<std::string> field;
            const std::vector<std::string> rank = ranked_abbrevs(rows);
            for (int i = 0; i < 4 && i < static_cast<int>(rank.size()); ++i) {
                field.push_back(rank[static_cast<std::size_t>(i)]);
            }
            for (const std::string& winner : round_winners(state, "Preliminary")) {
                field.push_back(winner);
            }
            sort_by_seed(field, rows);
            if (field.size() == 8) {
                if (league == "liiga") {
                    // Fixed quarterfinal: 1 plays the 5-12 winner, 2 plays the 6-11 winner, and so on.
                    // Winners are re-sorted, so pair best remaining bye with worst preliminary winner.
                    start_seeded_round(state, "Quarterfinal", field, 7);
                } else {
                    start_seeded_round(state, "Quarterfinal", field, 7);
                }
            }
        }
    }

    auto open_next_if_ready = [&](const std::string& current, const std::string& next, int best_of) {
        if (!round_finished(state, current)) {
            return;
        }
        for (const SeasonSeries& series : state.series) {
            if (series.round == next) {
                return;
            }
        }
        std::vector<std::string> winners = round_winners(state, current);
        sort_by_seed(winners, rows);
        if (winners.size() >= 2) {
            start_seeded_round(state, next, winners, best_of);
        }
    };

    if (league == "nhl") {
        // NHL does not reseed. Second-round pairs stay inside the first-round bracket.
        if (round_finished(state, "First round")) {
            bool opened = false;
            for (const SeasonSeries& series : state.series) {
                if (series.round == "Second round") {
                    opened = true;
                }
            }
            if (!opened) {
                std::vector<const SeasonSeries*> first;
                for (const SeasonSeries& series : state.series) {
                    if (series.round == "First round") {
                        first.push_back(&series);
                    }
                }
                // Series were opened in bracket order: four east, then four west.
                // Within a conference the pairs are (best vs WC, 2 vs 3) and (other vs WC, 2 vs 3).
                for (int conf = 0; conf < 2; ++conf) {
                    const int base = conf * 4;
                    if (static_cast<int>(first.size()) < base + 4) {
                        break;
                    }
                    const std::string w0 = first[static_cast<std::size_t>(base)]->winner;
                    const std::string w1 = first[static_cast<std::size_t>(base + 1)]->winner;
                    const std::string w2 = first[static_cast<std::size_t>(base + 2)]->winner;
                    const std::string w3 = first[static_cast<std::size_t>(base + 3)]->winner;
                    open_series(state, make_series(state, "Second round", w0, w1, seed_of(rows, w0),
                                                   seed_of(rows, w1), 7, false));
                    open_series(state, make_series(state, "Second round", w2, w3, seed_of(rows, w2),
                                                   seed_of(rows, w3), 7, false));
                }
            }
        }
        open_next_if_ready("Second round", "Conference final", 7);
        if (round_finished(state, "Conference final")) {
            bool opened = false;
            for (const SeasonSeries& series : state.series) {
                if (series.round == "Final") {
                    opened = true;
                }
            }
            if (!opened) {
                std::vector<std::string> winners = round_winners(state, "Conference final");
                if (winners.size() == 2) {
                    open_series(state, make_series(state, "Final", winners[0], winners[1],
                                                   seed_of(rows, winners[0]), seed_of(rows, winners[1]),
                                                   7, false));
                }
            }
        }
    } else if (league == "khl") {
        if (round_finished(state, "Conference quarterfinal")) {
            bool opened = false;
            for (const SeasonSeries& series : state.series) {
                if (series.round == "Quarterfinal") {
                    opened = true;
                }
            }
            if (!opened) {
                std::vector<std::string> west;
                std::vector<std::string> east;
                for (const SeasonSeries& series : state.series) {
                    if (series.round != "Conference quarterfinal" || !series.done) {
                        continue;
                    }
                    if (khl_west(series.winner)) {
                        west.push_back(series.winner);
                    } else {
                        east.push_back(series.winner);
                    }
                }
                sort_by_seed(west, rows);
                sort_by_seed(east, rows);
                if (west.size() == 4 && east.size() == 4) {
                    // Cross-conference: best west vs fourth east, second east vs third west,
                    // best east vs fourth west, second west vs third east.
                    open_series(state, make_series(state, "Quarterfinal", west[0], east[3],
                                                   seed_of(rows, west[0]), seed_of(rows, east[3]), 7,
                                                   false));
                    open_series(state, make_series(state, "Quarterfinal", east[1], west[2],
                                                   seed_of(rows, east[1]), seed_of(rows, west[2]), 7,
                                                   false));
                    open_series(state, make_series(state, "Quarterfinal", east[0], west[3],
                                                   seed_of(rows, east[0]), seed_of(rows, west[3]), 7,
                                                   false));
                    open_series(state, make_series(state, "Quarterfinal", west[1], east[2],
                                                   seed_of(rows, west[1]), seed_of(rows, east[2]), 7,
                                                   false));
                }
            }
        }
        // No reseeding in the semifinal: winners of each bracket half meet.
        if (round_finished(state, "Quarterfinal")) {
            bool opened = false;
            for (const SeasonSeries& series : state.series) {
                if (series.round == "Semifinal") {
                    opened = true;
                }
            }
            if (!opened) {
                std::vector<const SeasonSeries*> qf;
                for (const SeasonSeries& series : state.series) {
                    if (series.round == "Quarterfinal") {
                        qf.push_back(&series);
                    }
                }
                if (qf.size() == 4) {
                    open_series(state, make_series(state, "Semifinal", qf[0]->winner, qf[1]->winner,
                                                   seed_of(rows, qf[0]->winner),
                                                   seed_of(rows, qf[1]->winner), 7, false));
                    open_series(state, make_series(state, "Semifinal", qf[2]->winner, qf[3]->winner,
                                                   seed_of(rows, qf[2]->winner),
                                                   seed_of(rows, qf[3]->winner), 7, false));
                }
            }
        }
        open_next_if_ready("Semifinal", "Final", 7);
    } else {
        open_next_if_ready("Quarterfinal", "Semifinal", 7);
        open_next_if_ready("Semifinal", "Final", 7);
        if (league == "liiga" && round_finished(state, "Semifinal")) {
            bool bronze = false;
            for (const SeasonSeries& series : state.series) {
                if (series.round == "Bronze") {
                    bronze = true;
                }
            }
            if (!bronze) {
                std::vector<std::string> losers;
                for (const SeasonSeries& series : state.series) {
                    if (series.round == "Semifinal" && series.done) {
                        losers.push_back(series.winner == series.high ? series.low : series.high);
                    }
                }
                if (losers.size() == 2) {
                    open_series(state, make_series(state, "Bronze", losers[0], losers[1],
                                                   seed_of(rows, losers[0]), seed_of(rows, losers[1]),
                                                   1, false));
                }
            }
        }
    }

    for (const SeasonSeries& series : state.series) {
        if (series.round == "Final" && series.done) {
            state.champion = series.winner;
            state.phase = "done";
        }
    }
}

void refresh_season(const WorldDatabase& db, SeasonState& state) {
    if (state.phase == "preseason" && phase_complete(state, "preseason")) {
        state.phase = "regular";
    }
    if (state.phase == "regular" && phase_complete(state, "regular")) {
        start_playoffs(db, state);
    }
    advance_playoffs(db, state);
}

void note_series_result(SeasonState& state, const SeasonGame& game) {
    if (game.series_id < 0) {
        return;
    }
    SeasonSeries* series = find_series(state, game.series_id);
    if (!series || series->done) {
        return;
    }
    if (series->aggregate) {
        if (!series_games_done(state, series->id)) {
            return;
        }
        int high_goals = 0;
        int low_goals = 0;
        for (const SeasonGame& item : state.games) {
            if (item.series_id != series->id || !item.done) {
                continue;
            }
            if (item.home == series->high) {
                high_goals += item.home_goals;
                low_goals += item.away_goals;
            } else {
                high_goals += item.away_goals;
                low_goals += item.home_goals;
            }
        }
        series->wins_high = high_goals;
        series->wins_low = low_goals;
        series->done = true;
        series->winner = high_goals >= low_goals ? series->high : series->low;
        return;
    }
    if (game.home_goals == game.away_goals) {
        return;
    }
    const std::string winner = game.home_goals > game.away_goals ? game.home : game.away;
    if (winner == series->high) {
        series->wins_high += 1;
    } else {
        series->wins_low += 1;
    }
    const int need = series->best_of / 2 + 1;
    if (series->wins_high >= need || series->wins_low >= need || series->best_of == 1) {
        series->done = true;
        series->winner = series->wins_high > series->wins_low ? series->high : series->low;
    }
}

bool resolve_game(const WorldDatabase& db, SeasonState& state, SeasonGame& game,
                  const std::string& decided_by, std::string& error) {
    const Team* home = team_of(db, state.league_id, game.home);
    const Team* away = team_of(db, state.league_id, game.away);
    if (!home || !away) {
        error = "season game " + std::to_string(game.id) + " names a club that is not in the league";
        return false;
    }
    const SeasonRules& rules = season_rules(state.league_id);
    const bool playoff = game.phase == "playoff" || (game.phase == "playin" && !game.allow_tie);
    const SimOutcome outcome =
        simulate_match(*home, *away, season_game_seed(state.seed, game.id), playoff, game.allow_tie,
                       rules.regular_shootout && game.phase != "playoff");
    apply_outcome(game, outcome, decided_by);
    note_series_result(state, game);
    refresh_season(db, state);
    error.clear();
    return true;
}

std::string json_escape(const std::string& text) {
    std::string out;
    for (unsigned char ch : text) {
        switch (ch) {
            case '"':
                out += "\\\"";
                break;
            case '\\':
                out += "\\\\";
                break;
            case '\n':
                out += "\\n";
                break;
            default:
                out.push_back(static_cast<char>(ch));
                break;
        }
    }
    return out;
}

bool write_all(const std::string& path, const std::string& text, std::string& error) {
    const std::string tmp = path + ".tmp";
    FILE* file = std::fopen(tmp.c_str(), "wb");
    if (!file) {
        error = "could not write " + tmp;
        return false;
    }
    const std::size_t wrote = std::fwrite(text.data(), 1, text.size(), file);
    if (wrote != text.size() || std::fflush(file) != 0) {
        std::fclose(file);
        error = "could not finish writing " + tmp;
        return false;
    }
#ifdef _WIN32
    if (_commit(_fileno(file)) != 0) {
        std::fclose(file);
        error = "could not flush " + tmp;
        return false;
    }
#else
    if (fsync(fileno(file)) != 0) {
        std::fclose(file);
        error = "could not flush " + tmp;
        return false;
    }
#endif
    std::fclose(file);
#ifdef _WIN32
    if (!MoveFileExA(tmp.c_str(), path.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) {
        error = "could not replace " + path;
        return false;
    }
#else
    if (std::rename(tmp.c_str(), path.c_str()) != 0) {
        error = "could not replace " + path;
        return false;
    }
#endif
    error.clear();
    return true;
}

std::string serialize_state(const SeasonState& state) {
    std::ostringstream out;
    out << "{\n";
    out << "  \"version\": " << state.version << ",\n";
    out << "  \"seed\": \"" << state.seed << "\",\n";
    out << "  \"league\": \"" << json_escape(state.league_id) << "\",\n";
    out << "  \"team\": \"" << json_escape(season_player_team(state)) << "\",\n";
    out << "  \"phase\": \"" << json_escape(state.phase) << "\",\n";
    out << "  \"trophy\": \"" << json_escape(state.trophy) << "\",\n";
    out << "  \"champion\": \"" << json_escape(state.champion) << "\",\n";
    out << "  \"last_choice\": \"" << json_escape(state.last_choice) << "\",\n";
    out << "  \"in_progress_id\": " << state.in_progress_id << ",\n";
    out << "  \"in_progress_choice\": \"" << json_escape(state.in_progress_choice) << "\",\n";
    out << "  \"next_series_id\": " << state.next_series_id << ",\n";
    out << "  \"controls\": [\n";
    for (std::size_t i = 0; i < state.controls.size(); ++i) {
        const SeasonTeamControl& row = state.controls[i];
        out << "    {\"team\": \"" << json_escape(row.abbrev) << "\", \"control\": \""
            << season_control_name(row.control) << "\"}";
        out << (i + 1 < state.controls.size() ? ",\n" : "\n");
    }
    out << "  ],\n";
    out << "  \"games\": [\n";
    for (std::size_t i = 0; i < state.games.size(); ++i) {
        const SeasonGame& g = state.games[i];
        out << "    {\"id\": " << g.id << ", \"phase\": \"" << json_escape(g.phase) << "\", \"round\": \""
            << json_escape(g.round) << "\", \"home\": \"" << json_escape(g.home) << "\", \"away\": \""
            << json_escape(g.away) << "\", \"series\": " << g.series_id << ", \"n\": " << g.game_in_series
            << ", \"counts\": " << (g.counts_in_standings ? "true" : "false")
            << ", \"tie\": " << (g.allow_tie ? "true" : "false")
            << ", \"done\": " << (g.done ? "true" : "false") << ", \"hg\": " << g.home_goals
            << ", \"ag\": " << g.away_goals << ", \"hs\": " << g.home_shots << ", \"as\": " << g.away_shots
            << ", \"ot\": " << (g.overtime ? "true" : "false")
            << ", \"so\": " << (g.shootout ? "true" : "false") << ", \"by\": \"" << json_escape(g.decided_by)
            << "\", \"hc\": \"" << season_control_name(g.home_control) << "\", \"ac\": \""
            << season_control_name(g.away_control) << "\", \"ctrl\": \""
            << season_control_name(g.resolved_control) << "\", \"active\": \"" << json_escape(g.active_team)
            << "\", \"box\": \"" << json_escape(g.box) << "\"}";
        out << (i + 1 < state.games.size() ? ",\n" : "\n");
    }
    out << "  ],\n  \"series\": [\n";
    for (std::size_t i = 0; i < state.series.size(); ++i) {
        const SeasonSeries& s = state.series[i];
        out << "    {\"id\": " << s.id << ", \"round\": \"" << json_escape(s.round) << "\", \"high\": \""
            << json_escape(s.high) << "\", \"low\": \"" << json_escape(s.low) << "\", \"hs\": " << s.high_seed
            << ", \"ls\": " << s.low_seed << ", \"wh\": " << s.wins_high << ", \"wl\": " << s.wins_low
            << ", \"best\": " << s.best_of << ", \"agg\": " << (s.aggregate ? "true" : "false")
            << ", \"done\": " << (s.done ? "true" : "false") << ", \"winner\": \"" << json_escape(s.winner)
            << "\"}";
        out << (i + 1 < state.series.size() ? ",\n" : "\n");
    }
    out << "  ]\n}\n";
    return out.str();
}

std::string json_string(const json::Value& obj, const char* key) {
    const json::Value* value = obj.get(key);
    return value && value->is_string() ? value->string : std::string();
}

int json_int(const json::Value& obj, const char* key, int fallback = 0) {
    const json::Value* value = obj.get(key);
    return value && value->is_number() ? static_cast<int>(value->number) : fallback;
}

bool json_bool(const json::Value& obj, const char* key) {
    const json::Value* value = obj.get(key);
    return value && value->is_bool() && value->boolean;
}

bool parse_state(const std::string& text, SeasonState& state, std::string& error) {
    json::Value root;
    try {
        root = json::parse(text);
    } catch (const std::exception& ex) {
        error = std::string("season save is not valid JSON: ") + ex.what();
        return false;
    }
    if (!root.is_object()) {
        error = "season save is not an object";
        return false;
    }
    state = SeasonState{};
    state.version = json_int(root, "version", 1);
    const json::Value* seed = root.get("seed");
    if (seed && seed->is_string()) {
        state.seed = std::strtoull(seed->string.c_str(), nullptr, 10);
    } else if (seed && seed->is_number()) {
        state.seed = static_cast<std::uint64_t>(seed->number);
    }
    state.league_id = json_string(root, "league");
    const std::string legacy_team = json_string(root, "team");
    state.phase = json_string(root, "phase");
    state.trophy = json_string(root, "trophy");
    state.champion = json_string(root, "champion");
    state.last_choice = json_string(root, "last_choice");
    if (state.last_choice.empty()) {
        state.last_choice = "1p";
    }
    state.in_progress_id = json_int(root, "in_progress_id", -1);
    state.in_progress_choice = json_string(root, "in_progress_choice");
    state.next_series_id = json_int(root, "next_series_id", 1);
    const json::Value* controls = root.get("controls");
    if (controls && controls->is_array()) {
        for (const json::Value& item : controls->array) {
            SeasonTeamControl row;
            row.abbrev = upper_ascii(json_string(item, "team"));
            SeasonControl control = SeasonControl::Computer;
            season_control_from_name(json_string(item, "control"), control);
            row.control = control;
            if (!row.abbrev.empty()) {
                state.controls.push_back(row);
            }
        }
    }
    const json::Value* games = root.get("games");
    if (games && games->is_array()) {
        for (const json::Value& item : games->array) {
            SeasonGame game;
            game.id = json_int(item, "id");
            game.phase = json_string(item, "phase");
            game.round = json_string(item, "round");
            game.home = json_string(item, "home");
            game.away = json_string(item, "away");
            game.series_id = json_int(item, "series", -1);
            game.game_in_series = json_int(item, "n");
            game.counts_in_standings = json_bool(item, "counts");
            game.allow_tie = json_bool(item, "tie");
            game.done = json_bool(item, "done");
            game.home_goals = json_int(item, "hg");
            game.away_goals = json_int(item, "ag");
            game.home_shots = json_int(item, "hs");
            game.away_shots = json_int(item, "as");
            game.overtime = json_bool(item, "ot");
            game.shootout = json_bool(item, "so");
            game.decided_by = json_string(item, "by");
            SeasonControl home_control = SeasonControl::Computer;
            SeasonControl away_control = SeasonControl::Computer;
            SeasonControl resolved = SeasonControl::Computer;
            if (season_control_from_name(json_string(item, "hc"), home_control)) {
                game.home_control = home_control;
            }
            if (season_control_from_name(json_string(item, "ac"), away_control)) {
                game.away_control = away_control;
            }
            if (season_control_from_name(json_string(item, "ctrl"), resolved)) {
                game.resolved_control = resolved;
            }
            game.active_team = upper_ascii(json_string(item, "active"));
            game.box = json_string(item, "box");
            state.games.push_back(game);
        }
    }
    const json::Value* series = root.get("series");
    if (series && series->is_array()) {
        for (const json::Value& item : series->array) {
            SeasonSeries row;
            row.id = json_int(item, "id");
            row.round = json_string(item, "round");
            row.high = json_string(item, "high");
            row.low = json_string(item, "low");
            row.high_seed = json_int(item, "hs");
            row.low_seed = json_int(item, "ls");
            row.wins_high = json_int(item, "wh");
            row.wins_low = json_int(item, "wl");
            row.best_of = json_int(item, "best", 7);
            row.aggregate = json_bool(item, "agg");
            row.done = json_bool(item, "done");
            row.winner = json_string(item, "winner");
            state.series.push_back(row);
        }
    }
    if (state.controls.empty()) {
        fill_missing_controls(state, legacy_team);
    } else {
        fill_missing_controls(state, "");
    }
    error.clear();
    return true;
}

bool read_file(const std::string& path, std::string& text) {
    std::ifstream in(path, std::ios::binary);
    if (!in) {
        return false;
    }
    std::ostringstream ss;
    ss << in.rdbuf();
    text = ss.str();
    return true;
}

}  // namespace

const SeasonRules& season_rules(const std::string& league_id) {
    const std::string id = lower_ascii(league_id);
    for (const SeasonRules& rules : kRules) {
        if (rules.league_id == id) {
            return rules;
        }
    }
    return kRules[0];
}

bool season_league_supported(const std::string& league_id) {
    const std::string id = lower_ascii(league_id);
    for (const SeasonRules& rules : kRules) {
        if (rules.league_id == id) {
            return true;
        }
    }
    return false;
}

std::uint64_t season_game_seed(std::uint64_t season_seed, int game_id) {
    Rng rng(season_seed ^ (0xD1B54A32D192ED03ULL * static_cast<std::uint64_t>(game_id + 1)));
    return rng.next();
}

bool season_create(const WorldDatabase& db, const std::string& league_id, const std::string& team,
                   std::uint64_t seed, SeasonState& out, std::string& error) {
    if (!season_league_supported(league_id)) {
        error = "season mode supports the Core 7 leagues only";
        return false;
    }
    const League* league = league_of(db, league_id);
    const Team* club = team_of(db, league_id, team);
    if (!league || !club) {
        error = "club '" + team + "' is not in league '" + league_id + "'";
        return false;
    }
    out = SeasonState{};
    out.version = 2;
    out.seed = seed ? seed : 1;
    out.league_id = lower_ascii(league_id);
    out.trophy = season_rules(out.league_id).trophy;
    out.last_choice = "1p";
    const std::string player = upper_ascii(club->abbrev);
    for (const Team& row : league->teams) {
        SeasonTeamControl control;
        control.abbrev = upper_ascii(row.abbrev);
        control.control = control.abbrev == player ? SeasonControl::Player : SeasonControl::Computer;
        out.controls.push_back(control);
    }
    build_schedule(out, *league);
    error.clear();
    return true;
}

std::vector<SeasonStanding> season_standings(const WorldDatabase& db, const SeasonState& state) {
    return standings_for(db, state);
}

int season_next_game(const SeasonState& state) {
    for (std::size_t i = 0; i < state.games.size(); ++i) {
        if (!state.games[i].done) {
            return static_cast<int>(i);
        }
    }
    return -1;
}

const char* season_control_name(SeasonControl control) {
    switch (control) {
        case SeasonControl::Player:
            return "player";
        case SeasonControl::Coach:
            return "coach";
        case SeasonControl::Simulated:
            return "simulated";
        case SeasonControl::Computer:
        default:
            return "computer";
    }
}

bool season_control_from_name(const std::string& name, SeasonControl& out) {
    const std::string key = lower_ascii(name);
    if (key == "player") {
        out = SeasonControl::Player;
        return true;
    }
    if (key == "coach") {
        out = SeasonControl::Coach;
        return true;
    }
    if (key == "computer") {
        out = SeasonControl::Computer;
        return true;
    }
    if (key == "simulated") {
        out = SeasonControl::Simulated;
        return true;
    }
    return false;
}

SeasonControl season_team_control(const SeasonState& state, const std::string& abbrev) {
    const std::string club = upper_ascii(abbrev);
    for (const SeasonTeamControl& row : state.controls) {
        if (row.abbrev == club) {
            return row.control;
        }
    }
    return SeasonControl::Computer;
}

std::string season_player_team(const SeasonState& state) {
    for (const SeasonTeamControl& row : state.controls) {
        if (row.control == SeasonControl::Player) {
            return row.abbrev;
        }
    }
    return {};
}

bool season_human_in_game(const SeasonState& state, int game_index) {
    if (game_index < 0 || game_index >= static_cast<int>(state.games.size())) {
        return false;
    }
    const SeasonGame& game = state.games[static_cast<std::size_t>(game_index)];
    const SeasonControl home = season_team_control(state, game.home);
    const SeasonControl away = season_team_control(state, game.away);
    return home == SeasonControl::Player || home == SeasonControl::Coach ||
           away == SeasonControl::Player || away == SeasonControl::Coach;
}

bool season_user_in_game(const SeasonState& state, int game_index) {
    return season_human_in_game(state, game_index);
}

bool season_save(const std::string& path, const SeasonState& state, std::string& error) {
    return write_all(path, serialize_state(state), error);
}

bool season_sim_game(const WorldDatabase& db, SeasonState& state, int game_id,
                     const std::string& save_path, std::string& error) {
    SeasonGame* game = find_game(state, game_id);
    if (!game || game->done) {
        error = "that season game is already finished";
        return false;
    }
    SeasonState next = state;
    SeasonGame* copy = find_game(next, game_id);
    const int game_index = static_cast<int>(copy - next.games.data());
    const bool user_game = season_human_in_game(next, game_index);
    resolve_game_control(next, *copy, false, "");
    if (!resolve_game(db, next, *copy, "sim", error)) {
        return false;
    }
    if (user_game) {
        next.last_choice = "sim";
    }
    next.in_progress_id = -1;
    next.in_progress_choice.clear();
    if (!save_path.empty() && !season_save(save_path, next, error)) {
        return false;
    }
    state = std::move(next);
    return true;
}

bool season_sim_to_user_game(const WorldDatabase& db, SeasonState& state, const std::string& save_path,
                             std::string& error) {
    while (true) {
        const int index = season_next_game(state);
        if (index < 0) {
            error.clear();
            return true;
        }
        if (season_user_in_game(state, index)) {
            error.clear();
            return true;
        }
        const int id = state.games[static_cast<std::size_t>(index)].id;
        if (!season_sim_game(db, state, id, save_path, error)) {
            return false;
        }
    }
}

bool season_begin_played_game(SeasonState& state, int game_id, const std::string& choice,
                              const std::string& save_path, std::string& error) {
    if (choice != "1p" && choice != "2p") {
        error = "a played season game must be 1 Player or 2 Players";
        return false;
    }
    SeasonGame* game = find_game(state, game_id);
    if (!game || game->done) {
        error = "that season game is already finished";
        return false;
    }
    if (!season_user_in_game(state, static_cast<int>(game - state.games.data()))) {
        error = "only the chosen club's games can be played";
        return false;
    }
    SeasonState next = state;
    SeasonGame* pending = find_game(next, game_id);
    resolve_game_control(next, *pending, true, season_player_team(next));
    next.in_progress_id = game_id;
    next.in_progress_choice = choice;
    next.last_choice = choice;
    if (!save_path.empty() && !season_save(save_path, next, error)) {
        return false;
    }
    state = std::move(next);
    error.clear();
    return true;
}

bool season_finish_played_game(const WorldDatabase& db, SeasonState& state, int game_id, int home_goals,
                               int away_goals, int home_shots, int away_shots,
                               const std::string& save_path, std::string& error) {
    SeasonGame* game = find_game(state, game_id);
    if (!game || game->done) {
        error = "that season game is already finished";
        return false;
    }
    SeasonState next = state;
    SeasonGame* copy = find_game(next, game_id);
    if (copy->active_team.empty()) {
        resolve_game_control(next, *copy, true, season_player_team(next));
    }
    copy->home_shots = home_shots;
    copy->away_shots = away_shots;
    if (home_goals == away_goals && !copy->allow_tie) {
        // NHL '94 can finish level. The season still needs a winner, so the
        // fixed game seed decides overtime or the shootout and adds one goal.
        const Team* home = team_of(db, next.league_id, copy->home);
        const Team* away = team_of(db, next.league_id, copy->away);
        if (!home || !away) {
            error = "played game names a club that is not in the league";
            return false;
        }
        SimOutcome tie;
        tie.home_goals = home_goals;
        tie.away_goals = away_goals;
        Rng rng(season_game_seed(next.seed, copy->id) ^ 0x51EDULL);
        tie.overtime = true;
        const bool playoff = copy->phase == "playoff" || copy->phase == "playin";
        const bool shootout = !playoff && season_rules(next.league_id).regular_shootout && rng.range(100) >= 55;
        tie.shootout = shootout;
        if (rng.range(2) == 0) {
            tie.home_goals += 1;
        } else {
            tie.away_goals += 1;
        }
        apply_outcome(*copy, tie, next.in_progress_choice.empty() ? "1p" : next.in_progress_choice);
    } else {
        copy->done = true;
        copy->home_goals = home_goals;
        copy->away_goals = away_goals;
        copy->decided_by = next.in_progress_choice.empty() ? "1p" : next.in_progress_choice;
    }
    note_series_result(next, *copy);
    refresh_season(db, next);
    next.in_progress_id = -1;
    next.in_progress_choice.clear();
    if (!save_path.empty() && !season_save(save_path, next, error)) {
        return false;
    }
    state = std::move(next);
    error.clear();
    return true;
}

bool season_read(const std::string& path, SeasonState& state, std::string& error) {
    std::string text;
    if (!read_file(path, text)) {
        error = "could not read " + path;
        return false;
    }
    return parse_state(text, state, error);
}

bool season_load(const std::string& path, const WorldDatabase& db, SeasonState& state,
                 std::string& error) {
    SeasonState loaded;
    if (!season_read(path, loaded, error)) {
        return false;
    }
    if (loaded.in_progress_id >= 0) {
        SeasonGame* game = find_game(loaded, loaded.in_progress_id);
        if (game && !game->done) {
            if (!resolve_game(db, loaded, *game, "reload-sim", error)) {
                return false;
            }
            game->resolved_control = SeasonControl::Simulated;
        }
        loaded.in_progress_id = -1;
        loaded.in_progress_choice.clear();
        if (!season_save(path, loaded, error)) {
            return false;
        }
    }
    state = std::move(loaded);
    error.clear();
    return true;
}

std::string season_score_text(const SeasonGame& game) {
    if (!game.done) {
        return game.away + " at " + game.home;
    }
    std::string text = game.away + " " + std::to_string(game.away_goals) + ", " + game.home + " " +
                       std::to_string(game.home_goals);
    if (game.shootout) {
        text += " SO";
    } else if (game.overtime) {
        text += " OT";
    }
    return text;
}

}  // namespace nhl94_world
