#pragma once

#include "nhl94_world/types.hpp"

#include <cstdint>
#include <string>
#include <vector>

namespace nhl94_world {

// Per-team season control. v1 sets the chosen club to Player and every
// other club to Computer. Coach and Simulated are stored for later modes.
enum class SeasonControl {
    Player,
    Coach,
    Computer,
    Simulated
};

const char* season_control_name(SeasonControl control);
bool season_control_from_name(const std::string& name, SeasonControl& out);

struct SeasonTeamControl {
    std::string abbrev;
    SeasonControl control = SeasonControl::Computer;
};

// How a finished game was resolved. Empty while the game is still open.
// "1p" and "2p" are played games. "sim" is a hub simulation. "reload-sim"
// is the fixed-seed simulation applied when a played game was left unfinished.
// home_control, away_control, and resolved_control are the controls actually
// used for that game. They can differ from the season settings when two
// human clubs meet and one side is Computer-controlled for that game only.
struct SeasonGame {
    int id = 0;
    std::string phase;   // preseason, regular, playin, playoff
    std::string round;   // empty in the regular season
    std::string home;
    std::string away;
    int series_id = -1;
    int game_in_series = 0;
    bool counts_in_standings = false;
    bool allow_tie = false;  // NL play-in game 1 has no overtime
    bool done = false;
    int home_goals = 0;
    int away_goals = 0;
    int home_shots = 0;
    int away_shots = 0;
    bool overtime = false;
    bool shootout = false;
    std::string decided_by;  // 1p, 2p, sim, reload-sim
    SeasonControl home_control = SeasonControl::Computer;
    SeasonControl away_control = SeasonControl::Computer;
    SeasonControl resolved_control = SeasonControl::Computer;
    std::string active_team;  // club the human controlled, empty if none
    std::string box;          // short scorer summary from the sim
};

struct SeasonSeries {
    int id = 0;
    std::string round;
    std::string high;  // club with home ice, or the better regular-season seed
    std::string low;
    int high_seed = 0;
    int low_seed = 0;
    int wins_high = 0;
    int wins_low = 0;
    int best_of = 7;
    bool aggregate = false;  // NL play-in, two legs
    bool done = false;
    std::string winner;
};

struct SeasonStanding {
    std::string abbrev;
    int gp = 0;
    int wins = 0;
    int losses = 0;
    int otl = 0;
    int ties = 0;
    int reg_wins = 0;
    int ot_wins = 0;
    int so_wins = 0;
    int row = 0;  // regulation plus overtime wins, NHL ROW
    int gf = 0;
    int ga = 0;
    int pts = 0;
};

struct SeasonState {
    int version = 2;
    std::uint64_t seed = 0;
    std::string league_id;
    std::string phase = "regular";
    std::string trophy;
    std::string champion;
    // Last hub choice for a human game: "1p", "2p", or "sim". Default for the next game.
    std::string last_choice = "1p";
    int in_progress_id = -1;
    std::string in_progress_choice;
    std::vector<SeasonTeamControl> controls;
    std::vector<SeasonGame> games;
    std::vector<SeasonSeries> series;
    int next_series_id = 1;
};

struct SeasonRules {
    std::string league_id;
    int games_per_team = 0;
    int preseason_games = 0;
    bool three_point = false;  // false = NHL/KHL 2-1-0
    bool regular_shootout = true;
    std::string trophy;
    std::string schedule_note;
};

const SeasonRules& season_rules(const std::string& league_id);
bool season_league_supported(const std::string& league_id);

// Deterministic seed for one game. Same season seed and game id always match.
std::uint64_t season_game_seed(std::uint64_t season_seed, int game_id);

bool season_create(const WorldDatabase& db, const std::string& league_id, const std::string& team,
                   std::uint64_t seed, SeasonState& out, std::string& error);

std::vector<SeasonStanding> season_standings(const WorldDatabase& db, const SeasonState& state);

// Next unfinished game, or -1 when the season is complete.
int season_next_game(const SeasonState& state);
SeasonControl season_team_control(const SeasonState& state, const std::string& abbrev);
// First club set to Player. v1 has one. Empty when no club is Player.
std::string season_player_team(const SeasonState& state);
// True when either club is Player or Coach.
bool season_human_in_game(const SeasonState& state, int game_index);
bool season_user_in_game(const SeasonState& state, int game_index);

// Simulate one game and write the save before returning. The caller may
// display the result only after this returns true.
bool season_sim_game(const WorldDatabase& db, SeasonState& state, int game_id,
                     const std::string& save_path, std::string& error);

// Simulate unfinished games until the next game has a Player or Coach club,
// or the season ends. Each result is saved before the next game is simulated.
bool season_sim_to_user_game(const WorldDatabase& db, SeasonState& state,
                             const std::string& save_path, std::string& error);

// Record the 1P/2P choice and mark the game in progress. Saved before the
// match starts, so a quit or crash cannot replay it.
bool season_begin_played_game(SeasonState& state, int game_id, const std::string& choice,
                              const std::string& save_path, std::string& error);

// Store a played result. A level score in a game that cannot end tied is
// finished with that game's fixed-seed overtime or shootout.
bool season_finish_played_game(const WorldDatabase& db, SeasonState& state, int game_id,
                               int home_goals, int away_goals, int home_shots, int away_shots,
                               const std::string& save_path, std::string& error);

bool season_save(const std::string& path, const SeasonState& state, std::string& error);
// Read a save without resolving an unfinished played game.
bool season_read(const std::string& path, SeasonState& state, std::string& error);

// Load a save. An unfinished played game is resolved by its fixed-seed sim
// and written back before the state is returned.
bool season_load(const std::string& path, const WorldDatabase& db, SeasonState& state,
                 std::string& error);

std::string season_score_text(const SeasonGame& game);

}  // namespace nhl94_world
