#pragma once

#include "nhl94_world/rating_map.hpp"
#include "nhl94_world/types.hpp"

#include <string>

namespace nhl94_world {

struct LoadResult {
    bool ok = false;
    WorldDatabase db;
    std::string error;
};

LoadResult load_world_json_file(const std::string& path);
LoadResult load_world_json_file(const std::string& path, RatingScaleMode mode);
LoadResult load_world_json_text(const std::string& text, const std::string& origin = "<memory>");
LoadResult load_world_json_text(const std::string& text, const std::string& origin,
                                RatingScaleMode mode);
std::string validate_world(const WorldDatabase& db);

// Load the seven Core league files from a directory and merge them into one
// database. Each file is named `<league>_2025_26.json`.
LoadResult load_league_directory(const std::string& directory, RatingScaleMode mode);

}  // namespace nhl94_world
