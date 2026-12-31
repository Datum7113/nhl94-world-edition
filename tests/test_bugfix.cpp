#include "test_harness.hpp"

#include "nhl94_world/nhl94_bugfix.hpp"
#include "nhl94_world/nhl94_rom.hpp"
#include "nhl94_world/rom_crc.hpp"

#include <cstdint>
#include <string>
#include <vector>

void test_bugfix() {
    CHECK(nhl94_world::playoff_preserve_teammates(1));
    CHECK(!nhl94_world::playoff_preserve_teammates(2));
    CHECK(!nhl94_world::playoff_preserve_teammates(0));

    CHECK_EQ(nhl94_world::check_d0_before_double(120, 0), static_cast<std::uint16_t>(60));
    CHECK_EQ(nhl94_world::check_d0_before_double(120, 1), static_cast<std::uint16_t>(120));

    CHECK_EQ(nhl94_world::hot_cold_table_index(32, 4, 0), static_cast<std::uint16_t>(36));
    CHECK_EQ(nhl94_world::hot_cold_table_index(32, 4, 1), static_cast<std::uint16_t>(32));
    CHECK_EQ(nhl94_world::hot_cold_table_index(32, 16, 0), static_cast<std::uint16_t>(32));

    CHECK(nhl94_world::second_assist_keep_previous(4, 4, 0));
    CHECK(!nhl94_world::second_assist_keep_previous(4, 7, 0));
    CHECK(!nhl94_world::second_assist_keep_previous(4, 4, 1));

    std::vector<std::uint8_t> rom(nhl94_world::kNhl94RomSize, 0);
    rom[nhl94_world::kPlayoffTeammatesBeq] = 0x67;
    rom[nhl94_world::kPlayoffTeammatesBeq + 1] = 0x00;
    rom[nhl94_world::kPlayoffTeammatesBeq + 2] = 0x00;
    rom[nhl94_world::kPlayoffTeammatesBeq + 3] = 0x0C;
    rom[nhl94_world::kCheckDoubleAsl] = 0xE3;
    rom[nhl94_world::kCheckDoubleAsl + 1] = 0x40;

    std::string error;
    CHECK(nhl94_world::apply_nhl94_bugfix_patches(rom.data(), rom.size(), 0, error));
    CHECK_EQ(rom[nhl94_world::kPlayoffTeammatesBeq], static_cast<std::uint8_t>(0x4E));
    CHECK_EQ(rom[nhl94_world::kPlayoffTeammatesBeq + 1], static_cast<std::uint8_t>(0x71));
    CHECK_EQ(rom[nhl94_world::kPlayoffTeammatesBeq + 2], static_cast<std::uint8_t>(0x4E));
    CHECK_EQ(rom[nhl94_world::kPlayoffTeammatesBeq + 3], static_cast<std::uint8_t>(0x71));
    CHECK_EQ(rom[nhl94_world::kCheckDoubleAsl], static_cast<std::uint8_t>(0x4E));
    CHECK_EQ(rom[nhl94_world::kCheckDoubleAsl + 1], static_cast<std::uint8_t>(0x71));
    CHECK_EQ(nhl94_world::nhl94_game_checksum(rom.data(), rom.size()),
             nhl94_world::kNhl94GameChecksum);
    CHECK_EQ(nhl94_world::rom_header_checksum(rom.data(), rom.size()),
             static_cast<std::uint16_t>((rom[0x18E] << 8) | rom[0x18F]));

    // Applying the fixed patches again leaves the same bytes.
    CHECK(nhl94_world::apply_nhl94_bugfix_patches(rom.data(), rom.size(), 0, error));
    CHECK_EQ(rom[nhl94_world::kCheckDoubleAsl], static_cast<std::uint8_t>(0x4E));

    // Classic Quirks On restores the original check double and keeps the playoff fix.
    CHECK(nhl94_world::apply_nhl94_bugfix_patches(rom.data(), rom.size(), 1, error));
    CHECK_EQ(rom[nhl94_world::kCheckDoubleAsl], static_cast<std::uint8_t>(0xE3));
    CHECK_EQ(rom[nhl94_world::kCheckDoubleAsl + 1], static_cast<std::uint8_t>(0x40));
    CHECK_EQ(rom[nhl94_world::kPlayoffTeammatesBeq], static_cast<std::uint8_t>(0x4E));
    CHECK_EQ(nhl94_world::nhl94_game_checksum(rom.data(), rom.size()),
             nhl94_world::kNhl94GameChecksum);

    rom[nhl94_world::kPlayoffTeammatesBeq] = 0x00;
    CHECK(!nhl94_world::apply_nhl94_bugfix_patches(rom.data(), rom.size(), 0, error));
}
