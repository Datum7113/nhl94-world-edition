#include "nhl94_world/promotion.hpp"

#include <utility>

namespace nhl94_world {
namespace {

League* league_holding_team(WorldDatabase& db, const std::string& team_id, std::size_t& index_out) {
    for (League& league : db.leagues) {
        for (std::size_t i = 0; i < league.teams.size(); ++i) {
            if (league.teams[i].id == team_id) {
                index_out = i;
                return &league;
            }
        }
    }
    return nullptr;
}

bool pyramids_compatible(const League& a, const League& b) {
    if (a.pyramid_id.empty() || b.pyramid_id.empty()) {
        return true;
    }
    return a.pyramid_id == b.pyramid_id;
}

}  // namespace

MoveResult move_team(WorldDatabase& db, const std::string& team_id,
                     const std::string& dest_league_id) {
    MoveResult result;
    std::size_t index = 0;
    League* source = league_holding_team(db, team_id, index);
    if (!source) {
        result.error = "team '" + team_id + "' was not found";
        return result;
    }
    League* dest = db.find_league(dest_league_id);
    if (!dest) {
        result.error = "league '" + dest_league_id + "' was not found";
        return result;
    }
    if (source == dest) {
        result.ok = true;
        return result;
    }
    if (!pyramids_compatible(*source, *dest)) {
        result.error = "team '" + team_id + "' cannot move from pyramid '" + source->pyramid_id +
                       "' to '" + dest->pyramid_id + "'";
        return result;
    }

    Team moved = std::move(source->teams[index]);
    source->teams.erase(source->teams.begin() + static_cast<std::ptrdiff_t>(index));
    moved.league_id = dest->id;
    dest->teams.push_back(std::move(moved));
    result.ok = true;
    return result;
}

MoveResult swap_teams(WorldDatabase& db, const std::string& team_a_id,
                      const std::string& team_b_id) {
    MoveResult result;
    if (team_a_id == team_b_id) {
        result.error = "cannot swap a team with itself";
        return result;
    }
    std::size_t index_a = 0;
    std::size_t index_b = 0;
    League* league_a = league_holding_team(db, team_a_id, index_a);
    League* league_b = league_holding_team(db, team_b_id, index_b);
    if (!league_a) {
        result.error = "team '" + team_a_id + "' was not found";
        return result;
    }
    if (!league_b) {
        result.error = "team '" + team_b_id + "' was not found";
        return result;
    }
    if (league_a == league_b) {
        result.error = "swap requires teams in two different leagues";
        return result;
    }
    if (!pyramids_compatible(*league_a, *league_b)) {
        result.error = "teams '" + team_a_id + "' and '" + team_b_id +
                       "' are not in the same pyramid";
        return result;
    }

    Team team_a = std::move(league_a->teams[index_a]);
    Team team_b = std::move(league_b->teams[index_b]);
    team_a.league_id = league_b->id;
    team_b.league_id = league_a->id;
    league_a->teams[index_a] = std::move(team_b);
    league_b->teams[index_b] = std::move(team_a);
    result.ok = true;
    return result;
}

}  // namespace nhl94_world
