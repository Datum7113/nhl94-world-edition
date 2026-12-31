#include "test_harness.hpp"

#include "nhl94_world/nhl94_attrs.hpp"
#include "nhl94_world/nhl94_rom.hpp"
#include "nhl94_world/nhl94_world_bridge.h"
#include "nhl94_world/world_db.hpp"

#include <cstring>
#include <string>
#include <vector>

#ifndef NHL94_WORLD_SAMPLE_JSON
#define NHL94_WORLD_SAMPLE_JSON "data/sample/world_2025_26_sample.json"
#endif

extern "C" int nhl94_world_prepare_match(std::uint8_t* rom, std::size_t rom_size,
                                         std::uint8_t* wram, std::size_t wram_size);
extern "C" int nhl94_world_handle_arg(const char* key, const char* val);

void test_inject_and_roundtrip() {
    using namespace nhl94_world;

    CHECK_EQ(jersey_to_bcd(7), 0x07);
    CHECK_EQ(jersey_to_bcd(34), 0x34);
    CHECK_EQ(bcd_to_jersey(0x91), 91);
    CHECK_EQ(pack_nibble_pair(6, 5), 0x65);

    Player matthews;
    matthews.full_name = "Auston Matthews";
    matthews.jersey_number = 34;
    matthews.position = Position::C;
    matthews.handedness = Handedness::Left;
    matthews.ratings.weight = 8;
    matthews.ratings.agility = 6;
    matthews.ratings.speed = 5;
    matthews.ratings.offensive_awareness = 6;
    matthews.ratings.defensive_awareness = 4;
    matthews.ratings.shot_power = 6;
    matthews.ratings.shot_accuracy = 6;
    matthews.ratings.checking = 3;
    matthews.ratings.stick_handling = 6;
    matthews.ratings.passing = 5;
    matthews.ratings.endurance = 5;
    matthews.ratings.roughness = 2;
    matthews.ratings.aggression = 3;
    const PackedAttributes packed = pack_player_attributes(matthews);
    CHECK_EQ(packed.bytes[0], 0x34);
    CHECK_EQ(packed.bytes[1], 0x86);
    CHECK_EQ(packed.bytes[2], 0x56);
    CHECK_EQ(packed.bytes[3], 0x46);
    CHECK_EQ(packed.bytes[4], 0x30);
    CHECK_EQ(packed.bytes[5], 0x66);
    CHECK_EQ(packed.bytes[6], 0x52);
    CHECK_EQ(packed.bytes[7], 0x53);

    Player unpacked;
    unpack_player_attributes(packed, false, unpacked);
    CHECK_EQ(unpacked.jersey_number, 34);
    CHECK_EQ(unpacked.ratings.weight, 8);
    CHECK_EQ(unpacked.ratings.shot_accuracy, 6);
    CHECK(unpacked.handedness == Handedness::Left);

    Player goalie;
    goalie.position = Position::G;
    goalie.jersey_number = 60;
    goalie.ratings.weight = 6;
    goalie.ratings.agility = 5;
    goalie.ratings.speed = 3;
    goalie.ratings.defensive_awareness = 5;
    goalie.ratings.goalie_puck_control = 4;
    goalie.ratings.goalie_stick_right = 4;
    goalie.ratings.goalie_stick_left = 3;
    goalie.ratings.goalie_glove_right = 4;
    goalie.ratings.goalie_glove_left = 5;
    goalie.handedness = Handedness::Left;
    const PackedAttributes gpack = pack_player_attributes(goalie);
    CHECK_EQ(gpack.bytes[0], 0x60);
    CHECK_EQ(gpack.bytes[4], 0x00);
    CHECK_EQ(gpack.bytes[5], 0x00);
    CHECK_EQ(gpack.bytes[3], 0x54);
    CHECK_EQ(gpack.bytes[6], 0x43);
    CHECK_EQ(gpack.bytes[7], 0x45);
    CHECK(rom_attributes_are_goalie(gpack));
    CHECK(!rom_attributes_are_goalie(packed));

    Player left_goalie = goalie;
    unpack_player_attributes(gpack, true, left_goalie);
    CHECK(left_goalie.handedness == Handedness::Left);

    goalie.handedness = Handedness::Right;
    const PackedAttributes right_pack = pack_player_attributes(goalie);
    CHECK_EQ(right_pack.bytes[4], 0x01);
    CHECK_EQ(right_pack.bytes[5], 0x00);
    CHECK(rom_attributes_are_goalie(right_pack));
    Player right_goalie;
    unpack_player_attributes(right_pack, true, right_goalie);
    CHECK(right_goalie.handedness == Handedness::Right);
    CHECK_EQ(encode_goalie_count_word(1), 0x1000);
    CHECK_EQ(encode_goalie_count_word(2), 0x1100);
    CHECK_EQ(encode_goalie_count_word(3), 0x1110);
    CHECK_EQ(decode_goalie_count_word(0xD600), 2);
    CHECK_EQ(decode_goalie_count_word(0xB250), 3);
    CHECK_EQ(decode_goalie_count_word(0xCBC0), 3);

    const LoadResult loaded = load_world_json_file(NHL94_WORLD_SAMPLE_JSON);
    CHECK(loaded.ok);
    const Team* home = loaded.db.find_team("tor");
    const Team* away = loaded.db.find_team("frolunda");
    CHECK(home != nullptr);
    CHECK(away != nullptr);

    const EncodedTeamBlock encoded_home = encode_team_block(*home);
    CHECK_EQ(encoded_home.palette_off, 0x000C);
    CHECK_EQ(encoded_home.roster_info_off, 0x004C);
    CHECK_EQ(encoded_home.attr_count_off, 0x0050);
    CHECK_EQ(encoded_home.lineup_off, 0x0052);
    CHECK_EQ(encoded_home.player_list_off, 0x0092);
    CHECK_EQ(encoded_home.bytes[encoded_home.lineup_off], 0x01);
    CHECK_EQ(encoded_home.bytes[encoded_home.lineup_off + 7], 0x00);
    CHECK_EQ(encoded_home.bytes[encoded_home.attr_count_off], 0x11);
    CHECK_EQ(encoded_home.bytes[encoded_home.attr_count_off + 1], 0x00);

    // Even-length names have no pad byte: "Joseph Woll" is 11 letters -> length 14.
    const std::uint16_t first_name_len = static_cast<std::uint16_t>(
        (encoded_home.bytes[encoded_home.player_list_off] << 8) |
        encoded_home.bytes[encoded_home.player_list_off + 1]);
    CHECK_EQ(first_name_len, 14);

    std::vector<std::uint8_t> rom = make_synthetic_rom();
    rom[0x000E0000] = 0xA5;
    const InjectResult injected =
        inject_match_teams(rom.data(), rom.size(), *home, *away, 0, 1, kDefaultScratchOffset);
    if (!injected.ok) {
        std::fprintf(stderr, "inject failed: %s\n", injected.error.c_str());
    }
    CHECK(injected.ok);
    CHECK_EQ(injected.home_block_addr, kVerifiedFfTailOffset);
    CHECK_EQ(read_team_pointer(rom.data(), 0), injected.home_block_addr);
    CHECK_EQ(read_team_pointer(rom.data(), 1), injected.away_block_addr);
    CHECK_EQ(rom[0x000E0000], 0xA5);

    DecodedTeam decoded_home;
    std::string error;
    CHECK(decode_team_block(rom.data(), rom.size(), injected.home_block_addr, decoded_home, error));
    CHECK_EQ(decoded_home.city, std::string("Toronto"));
    CHECK_EQ(decoded_home.abbrev, std::string("TOR"));
    CHECK_EQ(decoded_home.name, std::string("Maple Leafs"));
    CHECK_EQ(decoded_home.players.size(), home->players.size());
    CHECK_EQ(decoded_home.players[0].full_name, std::string("Joseph Woll"));
    CHECK_EQ(decoded_home.players[0].jersey_number, 60);
    CHECK(decoded_home.players[0].position == Position::G);
    CHECK_EQ(decoded_home.home_palette[0], kCramIce);
    CHECK_EQ(decoded_home.home_palette[1], kCramDarkGrey);
    CHECK_EQ(decoded_home.home_palette[2], kCramBlack);
    CHECK_EQ(decoded_home.home_palette[6], kCramSkin);
    CHECK_EQ(decoded_home.home_palette[7], kCramSkinShadow);
    CHECK_EQ(decoded_home.home_palette[14], kCramShared14);
    CHECK_EQ(decoded_home.home_palette[15], kCramShared15);
    CHECK_EQ(decoded_home.away_palette[0], kCramIce);
    CHECK_EQ(decoded_home.away_palette[6], kCramSkin);

    bool found_matthews = false;
    for (const Player& player : decoded_home.players) {
        if (player.full_name == "Auston Matthews") {
            found_matthews = true;
            CHECK_EQ(player.jersey_number, 34);
            CHECK_EQ(player.ratings.shot_accuracy, 6);
        }
    }
    CHECK(found_matthews);

    DecodedTeam decoded_away;
    CHECK(decode_team_block(rom.data(), rom.size(), injected.away_block_addr, decoded_away, error));
    CHECK_EQ(decoded_away.city, std::string("Gothenburg"));
    CHECK_EQ(decoded_away.abbrev, std::string("FHC"));

    std::vector<std::uint8_t> wram(0x10000, 0);
    CHECK(apply_wram_match(wram.data(), wram.size(), 0, 1, injected.home_block_addr,
                           injected.away_block_addr, error));
    CHECK_EQ(wram[kHomeTeamWram + 1], 0);
    CHECK_EQ(wram[kVisTeamWram + 1], 1);

    char err[128];
    CHECK(nhl94_world_load_json(NHL94_WORLD_SAMPLE_JSON, err, sizeof(err)));
    CHECK_EQ(nhl94_world_rating_scale_mode(), 0);
    CHECK(nhl94_world_set_rating_scale_mode(1, err, sizeof(err)));
    CHECK_EQ(nhl94_world_rating_scale_mode(), 1);
    CHECK(nhl94_world_set_rating_scale_mode(0, err, sizeof(err)));
    CHECK_EQ(nhl94_world_rating_scale_mode(), 0);
    CHECK(!nhl94_world_set_rating_scale_mode(7, err, sizeof(err)));
    std::vector<std::uint8_t> rom2 = make_synthetic_rom();
    std::uint32_t home_addr = 0;
    std::uint32_t away_addr = 0;
    CHECK(nhl94_world_inject_match(rom2.data(), rom2.size(), "mtl", "djurgarden", 2, 3, 0, &home_addr,
                                   &away_addr, err, sizeof(err)));
    CHECK(home_addr != 0);
    CHECK_EQ(nhl94_world_rgb_to_cram(255, 255, 255), 0x0EEE);

    // Synthetic buffers must not be mistaken for the legal dump.
    CHECK_EQ(nhl94_world_rom_identity_ok(rom.data(), rom.size()), 0);

    CHECK(nhl94_world_handle_arg("--home-team", "tor"));
    CHECK(nhl94_world_handle_arg("--away-team", "mtl"));
    CHECK(nhl94_world_handle_arg("--world-json", NHL94_WORLD_SAMPLE_JSON));
    std::vector<std::uint8_t> rom3 = make_synthetic_rom();
    std::vector<std::uint8_t> wram3(0x10000, 0);
    CHECK(nhl94_world_prepare_match(rom3.data(), rom3.size(), wram3.data(), wram3.size()));
}
