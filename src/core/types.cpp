#include "nhl94_world/types.hpp"

namespace nhl94_world {

const League* WorldDatabase::find_league(const std::string& id) const {
    for (const League& league : leagues) {
        if (league.id == id) {
            return &league;
        }
    }
    return nullptr;
}

League* WorldDatabase::find_league(const std::string& id) {
    return const_cast<League*>(static_cast<const WorldDatabase*>(this)->find_league(id));
}

const Team* WorldDatabase::find_team(const std::string& id) const {
    for (const League& league : leagues) {
        for (const Team& team : league.teams) {
            if (team.id == id) {
                return &team;
            }
        }
    }
    return nullptr;
}

Team* WorldDatabase::find_team(const std::string& id) {
    return const_cast<Team*>(static_cast<const WorldDatabase*>(this)->find_team(id));
}

const char* to_string(RinkStandard value) {
    switch (value) {
        case RinkStandard::Nhl:
            return "nhl";
        case RinkStandard::Hybrid:
            return "hybrid";
        case RinkStandard::Iihf:
            return "iihf";
    }
    return "nhl";
}

const char* to_string(Position value) {
    switch (value) {
        case Position::C:
            return "C";
        case Position::LW:
            return "LW";
        case Position::RW:
            return "RW";
        case Position::LD:
            return "LD";
        case Position::RD:
            return "RD";
        case Position::G:
            return "G";
    }
    return "C";
}

const char* to_string(Handedness value) {
    return value == Handedness::Right ? "R" : "L";
}

bool parse_rink_standard(const std::string& text, RinkStandard& out) {
    if (text == "nhl" || text == "NHL") {
        out = RinkStandard::Nhl;
        return true;
    }
    if (text == "hybrid" || text == "Hybrid") {
        out = RinkStandard::Hybrid;
        return true;
    }
    if (text == "iihf" || text == "IIHF") {
        out = RinkStandard::Iihf;
        return true;
    }
    return false;
}

bool parse_position(const std::string& text, Position& out) {
    if (text == "C") {
        out = Position::C;
        return true;
    }
    if (text == "LW") {
        out = Position::LW;
        return true;
    }
    if (text == "RW") {
        out = Position::RW;
        return true;
    }
    if (text == "LD" || text == "D") {
        out = Position::LD;
        return true;
    }
    if (text == "RD") {
        out = Position::RD;
        return true;
    }
    if (text == "G") {
        out = Position::G;
        return true;
    }
    return false;
}

bool parse_handedness(const std::string& text, Handedness& out) {
    if (text == "L" || text == "left" || text == "Left") {
        out = Handedness::Left;
        return true;
    }
    if (text == "R" || text == "right" || text == "Right") {
        out = Handedness::Right;
        return true;
    }
    return false;
}

bool is_goalie(const Player& player) {
    return player.position == Position::G;
}

}  // namespace nhl94_world
