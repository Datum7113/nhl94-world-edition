#pragma once

#include "nhl94_world/types.hpp"

#include <string>

namespace nhl94_world {

struct MoveResult {
    bool ok = false;
    std::string error;
};

// Move a club to another league/division. Team id, colours, and roster stay
// with the club; only league membership and Team::league_id change.
MoveResult move_team(WorldDatabase& db, const std::string& team_id,
                     const std::string& dest_league_id);

// Swap two clubs between their current leagues. Typical promotion/relegation
// pair: one goes up, the other comes down. Team ids stay stable.
MoveResult swap_teams(WorldDatabase& db, const std::string& team_a_id,
                      const std::string& team_b_id);

}  // namespace nhl94_world
