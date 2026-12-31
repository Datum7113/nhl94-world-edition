#pragma once

#include <cstddef>
#include <cstdint>
#include <string>

namespace nhl94_world {

// Verified on CRC32 9438F5DD. Instruction bytes in g_rom do not change
// NHL94Recomp execution; the runtime hook applies the same decisions.
// These writes keep the loaded image consistent and let tests check the
// bytes. Every write repairs the NHL '94 boot sum and the Genesis header.

// Password decode at $0180A6. Without a 4-Way Play adapter the game forces
// pojoy 1 (Two Teammates) and pojoy 2 (Two Head to Head) to 4. The later
// apply at $017CCA subtracts 2 from values >= 2, so head-to-head survives
// only because 2 becomes 4 and then 2. Teammates becomes 4, then 2.
// NOP the beq at $0180B4 so pojoy 1 is left alone. pojoy 2 still becomes 4.
inline constexpr std::uint32_t kPlayoffTeammatesBeq = 0x000180B4u;

// Check formula at $013D64. A person-controlled checker doubles 120 to 240,
// then the weight subtract and add wrap in a byte. The C-then-B NOP of the
// beq at $013D6C makes every checker use 240 and makes the wrap worse.
// NOP the asl at $013D70 so every checker stays at 120. 120 - weight +
// weight stays inside 0..240, and C-then-B no longer changes the formula.
inline constexpr std::uint32_t kCheckDoubleAsl = 0x00013D70u;

// Hot/cold. AttributeCalc at $0F7102 clears the rating number, so every
// rating reads hot/cold byte 0. The fix is a hook at $0F7110, not a byte
// write: the rating has to be added back after the player index is shifted.
inline constexpr std::uint32_t kHotColdIndexRead = 0x000F7110u;
inline constexpr std::uint32_t kHotColdRatingWram = 0x00FFBF14u;

// Second assist. Both touch paths copy the first assist onto the second
// assist. A give-and-go back to the first-assist player overwrites the
// older second assist. The hook keeps the old second assist when the new
// player is already the first assist.
inline constexpr std::uint32_t kAssistShiftHome = 0x00010188u;
inline constexpr std::uint32_t kAssistShiftHomeNext = 0x0001018Eu;
inline constexpr std::uint32_t kAssistShiftAway = 0x000F6CE4u;
inline constexpr std::uint32_t kAssistShiftAwayNext = 0x000F6CEAu;

inline constexpr std::uint32_t kPojoyWram = 0x00FFCEF0u;

// classic_quirks: 0 = fixed (default), 1 = original 1994 behavior.
// The playoff fix is always applied. Quirk bytes are written only when
// classic_quirks is 0.
bool apply_nhl94_bugfix_patches(std::uint8_t* rom, std::size_t rom_size, int classic_quirks,
                                std::string& error);

// True when the password decode should leave Two Teammates unchanged.
bool playoff_preserve_teammates(std::uint16_t pojoy);

// Person-controlled checks double D0. When quirks are fixed, start at 60
// so the original asl still produces 120.
std::uint16_t check_d0_before_double(std::uint16_t d0, int classic_quirks);

// Add the rating number back onto the player*16 index when quirks are fixed.
std::uint16_t hot_cold_table_index(std::uint16_t player_times_16, std::uint16_t rating,
                                   int classic_quirks);

// Keep the previous second assist when the new puck carrier is already the
// first assist.
bool second_assist_keep_previous(std::uint16_t new_player, std::uint16_t first_assist,
                                 int classic_quirks);

}  // namespace nhl94_world
