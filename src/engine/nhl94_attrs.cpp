#include "nhl94_world/nhl94_attrs.hpp"

#include <algorithm>

namespace nhl94_world {
namespace {

std::uint8_t clip4(std::uint8_t value) {
    return static_cast<std::uint8_t>(value & 0x0Fu);
}

}  // namespace

std::uint8_t jersey_to_bcd(int jersey_number) {
    const int n = std::max(0, std::min(99, jersey_number));
    return static_cast<std::uint8_t>(((n / 10) << 4) | (n % 10));
}

int bcd_to_jersey(std::uint8_t bcd) {
    return ((bcd >> 4) * 10) + (bcd & 0x0F);
}

std::uint8_t pack_nibble_pair(std::uint8_t high, std::uint8_t low) {
    return static_cast<std::uint8_t>((clip4(high) << 4) | clip4(low));
}

void unpack_nibble_pair(std::uint8_t packed, std::uint8_t& high, std::uint8_t& low) {
    high = static_cast<std::uint8_t>((packed >> 4) & 0x0F);
    low = static_cast<std::uint8_t>(packed & 0x0F);
}

PackedAttributes pack_player_attributes(const Player& player) {
    PackedAttributes packed;
    const PlayerRatings& r = player.ratings;
    packed.bytes[0] = jersey_to_bcd(player.jersey_number);
    packed.bytes[1] = pack_nibble_pair(r.weight, r.agility);
    packed.bytes[2] = pack_nibble_pair(r.speed, r.offensive_awareness);

    if (is_goalie(player)) {
        const std::uint8_t puck = r.goalie_puck_control ? r.goalie_puck_control : r.shot_power;
        packed.bytes[3] = pack_nibble_pair(r.defensive_awareness, puck);
        // Goalie handedness is the catching-glove hand. On CRC32 9438F5DD,
        // byte 4 is 00 for catches Left (regular) and 01 for catches Right
        // (full right). Byte 5 stays 00. Grant Fuhr, Tom Barrasso, and
        // Patrick Roy are original full-right examples.
        packed.bytes[4] = player.handedness == Handedness::Right ? 1 : 0;
        packed.bytes[5] = 0;
        const std::uint8_t stick_r = r.goalie_stick_right ? r.goalie_stick_right : r.endurance;
        const std::uint8_t stick_l = r.goalie_stick_left ? r.goalie_stick_left : r.roughness;
        const std::uint8_t glove_r = r.goalie_glove_right ? r.goalie_glove_right : r.passing;
        const std::uint8_t glove_l = r.goalie_glove_left ? r.goalie_glove_left : r.aggression;
        packed.bytes[6] = pack_nibble_pair(stick_r, stick_l);
        packed.bytes[7] = pack_nibble_pair(glove_r, glove_l);
        return packed;
    }

    packed.bytes[3] = pack_nibble_pair(r.defensive_awareness, r.shot_power);
    // Low nibble bit 0: even = left shot, odd = right shot (nhl94.com).
    const std::uint8_t hand = player.handedness == Handedness::Right ? 1 : 0;
    packed.bytes[4] = pack_nibble_pair(r.checking, hand);
    packed.bytes[5] = pack_nibble_pair(r.stick_handling, r.shot_accuracy);
    packed.bytes[6] = pack_nibble_pair(r.endurance, r.roughness);
    packed.bytes[7] = pack_nibble_pair(r.passing, r.aggression);
    return packed;
}

void unpack_player_attributes(const PackedAttributes& packed, bool goalie, Player& player) {
    player.jersey_number = bcd_to_jersey(packed.bytes[0]);
    unpack_nibble_pair(packed.bytes[1], player.ratings.weight, player.ratings.agility);
    unpack_nibble_pair(packed.bytes[2], player.ratings.speed, player.ratings.offensive_awareness);
    unpack_nibble_pair(packed.bytes[3], player.ratings.defensive_awareness, player.ratings.shot_power);

    if (goalie) {
        player.position = Position::G;
        player.handedness = (packed.bytes[4] & 1u) ? Handedness::Right : Handedness::Left;
        player.ratings.shot_accuracy = 0;
        player.ratings.checking = 0;
        player.ratings.stick_handling = 0;
        player.ratings.goalie_puck_control = player.ratings.shot_power;
        unpack_nibble_pair(packed.bytes[6], player.ratings.goalie_stick_right,
                           player.ratings.goalie_stick_left);
        unpack_nibble_pair(packed.bytes[7], player.ratings.goalie_glove_right,
                           player.ratings.goalie_glove_left);
        player.ratings.endurance = player.ratings.goalie_stick_right;
        player.ratings.roughness = player.ratings.goalie_stick_left;
        player.ratings.passing = player.ratings.goalie_glove_right;
        player.ratings.aggression = player.ratings.goalie_glove_left;
        return;
    }

    std::uint8_t checking = 0;
    std::uint8_t hand = 0;
    unpack_nibble_pair(packed.bytes[4], checking, hand);
    player.ratings.checking = checking;
    player.handedness = (hand & 1u) ? Handedness::Right : Handedness::Left;
    unpack_nibble_pair(packed.bytes[5], player.ratings.stick_handling, player.ratings.shot_accuracy);
    unpack_nibble_pair(packed.bytes[6], player.ratings.endurance, player.ratings.roughness);
    unpack_nibble_pair(packed.bytes[7], player.ratings.passing, player.ratings.aggression);
}

bool rom_attributes_are_goalie(const PackedAttributes& packed) {
    // Live dump: goalies store handedness in byte 4 (0 or 1) and 0 in byte 5.
    return packed.bytes[5] == 0 && (packed.bytes[4] & 0xFEu) == 0;
}

std::uint16_t encode_goalie_count_word(int goalie_count) {
    // CountRatingNibbles ($009F40) returns the 1-based index of the last
    // non-zero nibble. On CRC32 9438F5DD that value equals the goalie count.
    const int n = goalie_count < 1 ? 1 : (goalie_count > 4 ? 4 : goalie_count);
    std::uint16_t word = 0;
    for (int i = 0; i < n; ++i) {
        word = static_cast<std::uint16_t>((word << 4) | 0x1);
    }
    word = static_cast<std::uint16_t>(word << (4 * (4 - n)));
    return word;
}

int decode_goalie_count_word(std::uint16_t word) {
    int d0 = 0;
    std::uint16_t d1 = word;
    do {
        ++d0;
        d1 = static_cast<std::uint16_t>(d1 << 4);
    } while (d1 != 0);
    return d0;
}

}  // namespace nhl94_world
