#pragma once

#include "nhl94_world/types.hpp"

#include <cstdint>
#include <string>
#include <vector>

namespace nhl94_world {

// Runtime badge used until a club supplies its own logo file.
// Fill is the home colour. Border is the accent colour when the club has one,
// otherwise the away colour.
struct ClubBadge {
    Rgb888 fill;
    Rgb888 border;
    std::string abbrev;
};

struct ClubLogoImage {
    int width = 0;
    int height = 0;
    std::vector<std::uint8_t> rgba;
};

ClubBadge club_badge(const Team& team);

// data/leagues -> data/logos/<league>/<ABBR>.png
// A later logo pack can drop files on this path. Missing files keep the badge.
std::string club_logo_path(const std::string& league_dir, const std::string& league_id,
                           const std::string& abbrev);

// Loads an 8-bit PNG (RGB, RGBA, or indexed). Returns false when the file is
// absent or unreadable. The caller then draws the generated badge.
bool load_club_logo_png(const std::string& path, ClubLogoImage& out, std::string& error);

}  // namespace nhl94_world
