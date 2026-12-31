#pragma once

#include "nhl94_world/types.hpp"

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace nhl94_world {

// NHL '94 USA/EU layout verified against CRC32 9438F5DD. See docs/MAINTAINER_REVIEW.md.
inline constexpr std::uint32_t kTeamPointerTable = 0x00030Au;
inline constexpr std::uint32_t kTeam0Pointer = 0x00030Eu;
inline constexpr int kNhl94TeamSlots = 28;
inline constexpr int kNhl94MaxRoster = 26;
inline constexpr int kNhl94MaxGoalies = 4;
inline constexpr int kNhl94MaxRomName = 20;
// $0E0000 is live ROM data on CRC32 9438F5DD. Auto placement (scratch=0)
// overwrites the target team slots in place when the encoded blocks fit,
// otherwise uses the verified 0xFF tail at $0FFB10 (1264 bytes). Full 26-man
// Core 7 blocks do not fit that tail. The recompiled runtime maps
// $100000..$3FFFFF to g_rom with no 1 MB mirror, so a buffer larger than the
// cartridge image can hold those blocks at $100000.
inline constexpr std::uint32_t kDefaultScratchOffset = 0u;
inline constexpr std::uint32_t kVerifiedFfTailOffset = 0x000FFB10u;
inline constexpr std::uint32_t kVerifiedFfTailSize = 1264u;
inline constexpr std::uint32_t kExpandedRomBase = 0x00100000u;
inline constexpr std::uint32_t kExpandedRomSize = 0x00400000u;
inline constexpr std::uint16_t kCramIce = 0x0EE8;
inline constexpr std::uint16_t kCramDarkGrey = 0x0222;
inline constexpr std::uint16_t kCramBlack = 0x0000;
inline constexpr std::uint16_t kCramSkin = 0x088C;
inline constexpr std::uint16_t kCramSkinShadow = 0x066A;
inline constexpr std::uint16_t kCramShared14 = 0x048C;
inline constexpr std::uint16_t kCramShared15 = 0x0A84;
inline constexpr std::uint32_t kHomeTeamWram = 0xC330u;
inline constexpr std::uint32_t kVisTeamWram = 0xC332u;
// LoadDefMenuOptions at $017C72 copies nine menu words from $017C8E to
// $FFD048. Team 1 is the home side and Team 2 is the visitor. The stock
// defaults are Montreal (11) and Los Angeles (10).
inline constexpr std::uint32_t kMenuDefaultsRom = 0x00017C8Eu;
inline constexpr std::uint32_t kMenuTeam1DefaultRom = 0x00017C92u;
inline constexpr std::uint32_t kMenuTeam2DefaultRom = 0x00017C94u;
inline constexpr std::uint32_t kMenuPeriodDefaultRom = 0x00017C96u;
inline constexpr std::uint32_t kMenuLineDefaultRom = 0x00017C9Eu;
inline constexpr std::uint32_t kMenuOptionsWram = 0xD048u;
// VBlank handler pointer. Team select, the matchup card, and the pre-game
// menu each install a distinct handler on CRC32 9438F5DD.
inline constexpr std::uint32_t kVblankPtrWram = 0xB03Au;
inline constexpr std::uint32_t kTeamSelectVblank = 0x00017C42u;
inline constexpr std::uint32_t kMatchupVblank = 0x00015E4Cu;
inline constexpr std::uint32_t kPregameVblank = 0x00015D9Au;
inline constexpr std::uint32_t kMenuTeam1Wram = 0xD04Cu;
inline constexpr std::uint32_t kMenuTeam2Wram = 0xD04Eu;
inline constexpr std::uint32_t kHomeTeamRecord = 0xC6CEu;
inline constexpr std::uint32_t kAwayTeamRecord = 0xCA32u;
inline constexpr std::uint32_t kTeamRecordSize = 0x364u;
inline constexpr std::uint32_t kTeamRecordDataPtr = 0x1Eu;

struct EncodedTeamBlock {
    std::vector<std::uint8_t> bytes;
    std::uint16_t player_list_off = 0;
    std::uint16_t palette_off = 0;
    std::uint16_t names_off = 0;
    std::uint16_t lineup_off = 0;
    std::uint16_t roster_info_off = 0;
    std::uint16_t attr_count_off = 0;
};

struct DecodedTeam {
    std::string city;
    std::string abbrev;
    std::string name;
    std::string arena;
    std::vector<Player> players;
    std::uint16_t home_palette[16] = {};
    std::uint16_t away_palette[16] = {};
};

struct InjectResult {
    bool ok = false;
    std::string error;
    std::uint32_t home_block_addr = 0;
    std::uint32_t away_block_addr = 0;
};

// Full JSON rosters may exceed NHL '94 limits. This picks a match-ready
// subset: up to 4 goalies, then the most-used unique-jersey skaters, 26 max.
std::vector<Player> select_match_roster(const Team& team);
std::string ascii_fold_rom_name(const std::string& text);

EncodedTeamBlock encode_team_block(const Team& team);
bool decode_team_block(const std::uint8_t* rom, std::size_t rom_size, std::uint32_t block_addr,
                       DecodedTeam& out, std::string& error);

std::uint32_t read_team_pointer(const std::uint8_t* rom, int team_slot);
void write_team_pointer(std::uint8_t* rom, int team_slot, std::uint32_t block_addr);

InjectResult inject_match_teams(std::uint8_t* rom, std::size_t rom_size, const Team& home,
                                const Team& away, int home_slot, int away_slot,
                                std::uint32_t scratch_offset = kDefaultScratchOffset);

bool apply_wram_match(std::uint8_t* wram, std::size_t wram_size, int home_slot, int away_slot,
                      std::uint32_t home_block_addr, std::uint32_t away_block_addr,
                      std::string& error);

// When the image contains NHL '94's LoadDefMenuOptions table, point Team 1
// at the home slot and Team 2 at the away slot. Synthetic test images lack
// that table and are left unchanged. The caller repairs the boot checksum.
bool apply_team_select_defaults(std::uint8_t* rom, std::size_t rom_size, int home_slot,
                                int away_slot, std::string& error);

// Write the seven non-team setup words beside the Team 1 / Team 2 defaults.
// LoadDefMenuOptions copies them to $FFD048 when the 1994 setup screen opens.
// Synthetic images without that loader are left unchanged.
bool apply_menu_option_defaults(std::uint8_t* rom, std::size_t rom_size, int play_mode, int players,
                                int period_length, int goalies, int user_records, int penalties,
                                int line_changes, std::string& error);

// Build a 1 MB synthetic image with a team pointer table. Used by tests; not a ROM dump.
std::vector<std::uint8_t> make_synthetic_rom();

// Genesis header checksum: big-endian word sum of bytes $000200..end, stored at $00018E.
// Injection changes ROM data after the runner's identity check, so the in-memory
// header word is refreshed before the game's boot checksum runs.
bool refresh_rom_header_checksum(std::uint8_t* rom, std::size_t rom_size, std::string& error);
std::uint16_t rom_header_checksum(const std::uint8_t* rom, std::size_t rom_size);

// NHL '94's own boot check, Calc_Checksum at $0FFAC0. It sums big-endian
// longwords from $000000 for $3FEB0 longs, skipping the long at $00018C, and
// compares the sum with the immediate $8AB9F121. That immediate is baked into
// the recompiled C, so a modified image must keep the original sum. The free
// tail at $0FFB10 is outside the summed range; team-pointer writes are not.
// $01AD98 is 0xFF padding after the Z80 sound-init routine and is the
// compensation longword.
inline constexpr std::uint32_t kNhl94GameChecksum = 0x8AB9F121u;
inline constexpr std::uint32_t kNhl94ChecksumPadOffset = 0x0001AD98u;
std::uint32_t nhl94_game_checksum(const std::uint8_t* rom, std::size_t rom_size);
bool repair_nhl94_game_checksum(std::uint8_t* rom, std::size_t rom_size, std::uint32_t expected,
                                std::string& error);

}  // namespace nhl94_world
