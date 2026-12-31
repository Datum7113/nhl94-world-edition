#pragma once

#include "nhl94_world/rating_map.hpp"
#include "nhl94_world/types.hpp"

#include <cstdint>
#include <string>

namespace nhl94_world {

// CLI / world_edition.ini selection. Defaults are SKA (KHL) at home and
// Toronto (NHL) away, WorldAbsolute ratings, slots 0 and 1.
// Option words are the 1994 setup values written to $017C8E / $FFD048.
struct MatchSelection {
    std::string home_league = "khl";
    std::string home = "SKA";
    std::string away_league = "nhl";
    std::string away = "TOR";
    std::string rating_mode = "world";
    std::string data_dir = "data/leagues";
    int home_slot = 0;
    int away_slot = 1;
    // false boots the unmodified cartridge image. --world-off and
    // world_edition=off set this. CLI overrides the ini file.
    bool enabled = true;
    // 0 = auto placement (original slots, else the verified FF tail).
    // Tests pass $080000 on the synthetic image so a full 26-man roster fits.
    std::uint32_t scratch_offset = 0;
    // 1994 setup defaults. Play Mode 0 is the single-game mode, labeled
    // Exhibition in the World Edition menu until Regular Season schedules exist.
    int play_mode = 0;
    int players = 1;
    int period_length = 1;
    int goalies = 0;
    int user_records = 1;
    int penalties = 0;
    int line_changes = 1;
    // 0 = fixed original bugs (default). 1 = original 1994 gameplay.
    int classic_quirks = 0;
};

struct MatchSetupResult {
    bool ok = false;
    std::string error;
    std::string home_id;
    std::string away_id;
    std::uint32_t home_block_addr = 0;
    std::uint32_t away_block_addr = 0;
    std::uint32_t home_block_size = 0;
    std::uint32_t away_block_size = 0;
    int home_players = 0;
    int away_players = 0;
};

RatingScaleMode rating_mode_from_name(const std::string& name, bool& ok);
bool apply_match_arg(MatchSelection& selection, const char* key, const char* val);
bool load_match_ini(const std::string& path, MatchSelection& selection, std::string& error);
bool save_match_ini(const std::string& path, const MatchSelection& selection, std::string& error);
std::string describe_league_abbrevs(const WorldDatabase& db, const std::string& league_id);
const Team* find_league_team(const WorldDatabase& db, const std::string& league_id,
                             const std::string& abbrev_or_id);

// Load the Core 7 directory, resolve the two clubs, inject them into the
// chosen NHL '94 slots, restore NHL '94's boot longword sum, and refresh
// the Genesis header checksum.
MatchSetupResult inject_selected_match(std::uint8_t* rom, std::size_t rom_size,
                                       const MatchSelection& selection);

}  // namespace nhl94_world
