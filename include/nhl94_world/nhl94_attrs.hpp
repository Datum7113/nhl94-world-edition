#pragma once

#include "nhl94_world/types.hpp"

#include <cstdint>

namespace nhl94_world {

// Packed 8-byte NHL '94 attribute trailer that follows a player's name.
struct PackedAttributes {
    std::uint8_t bytes[8] = {};
};

std::uint8_t jersey_to_bcd(int jersey_number);
int bcd_to_jersey(std::uint8_t bcd);

std::uint8_t pack_nibble_pair(std::uint8_t high, std::uint8_t low);
void unpack_nibble_pair(std::uint8_t packed, std::uint8_t& high, std::uint8_t& low);

PackedAttributes pack_player_attributes(const Player& player);
void unpack_player_attributes(const PackedAttributes& packed, bool goalie, Player& player);
bool rom_attributes_are_goalie(const PackedAttributes& packed);
std::uint16_t encode_goalie_count_word(int goalie_count);
int decode_goalie_count_word(std::uint16_t word);

}  // namespace nhl94_world
