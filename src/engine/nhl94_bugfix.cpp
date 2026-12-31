#include "nhl94_world/nhl94_bugfix.hpp"

#include "nhl94_world/nhl94_rom.hpp"
#include "nhl94_world/rom_crc.hpp"

namespace nhl94_world {
namespace {

bool bytes_are(const std::uint8_t* rom, std::uint32_t addr, const std::uint8_t* expect,
               std::size_t count) {
    for (std::size_t i = 0; i < count; ++i) {
        if (rom[addr + i] != expect[i]) {
            return false;
        }
    }
    return true;
}

bool write_checked(std::uint8_t* rom, std::uint32_t addr, const std::uint8_t* original,
                   const std::uint8_t* patched, std::size_t count, std::string& error) {
    if (bytes_are(rom, addr, patched, count)) {
        return true;
    }
    if (!bytes_are(rom, addr, original, count)) {
        error = "NHL '94 bug-fix site does not match CRC32 9438F5DD";
        return false;
    }
    for (std::size_t i = 0; i < count; ++i) {
        rom[addr + i] = patched[i];
    }
    return true;
}

}  // namespace

bool playoff_preserve_teammates(std::uint16_t pojoy) {
    return pojoy == 1;
}

std::uint16_t check_d0_before_double(std::uint16_t d0, int classic_quirks) {
    if (classic_quirks) {
        return d0;
    }
    return 60;
}

std::uint16_t hot_cold_table_index(std::uint16_t player_times_16, std::uint16_t rating,
                                   int classic_quirks) {
    if (classic_quirks || rating > 15) {
        return player_times_16;
    }
    return static_cast<std::uint16_t>(player_times_16 + rating);
}

bool second_assist_keep_previous(std::uint16_t new_player, std::uint16_t first_assist,
                                 int classic_quirks) {
    return !classic_quirks && new_player == first_assist;
}

bool apply_nhl94_bugfix_patches(std::uint8_t* rom, std::size_t rom_size, int classic_quirks,
                                std::string& error) {
    if (!rom || rom_size < kNhl94RomSize) {
        error = "ROM image is too small for the NHL '94 bug-fix sites";
        return false;
    }

    const std::uint8_t playoff_original[] = {0x67, 0x00, 0x00, 0x0C};
    const std::uint8_t playoff_patched[] = {0x4E, 0x71, 0x4E, 0x71};
    if (!write_checked(rom, kPlayoffTeammatesBeq, playoff_original, playoff_patched, 4, error)) {
        return false;
    }

    const std::uint8_t check_original[] = {0xE3, 0x40};
    const std::uint8_t check_patched[] = {0x4E, 0x71};
    if (classic_quirks) {
        if (!bytes_are(rom, kCheckDoubleAsl, check_original, 2) &&
            !bytes_are(rom, kCheckDoubleAsl, check_patched, 2)) {
            error = "NHL '94 check site does not match CRC32 9438F5DD";
            return false;
        }
        if (bytes_are(rom, kCheckDoubleAsl, check_patched, 2)) {
            rom[kCheckDoubleAsl] = check_original[0];
            rom[kCheckDoubleAsl + 1] = check_original[1];
        }
    } else if (!write_checked(rom, kCheckDoubleAsl, check_original, check_patched, 2, error)) {
        return false;
    }

    if (!repair_nhl94_game_checksum(rom, rom_size, kNhl94GameChecksum, error)) {
        return false;
    }
    if (!refresh_rom_header_checksum(rom, rom_size, error)) {
        return false;
    }
    error.clear();
    return true;
}

}  // namespace nhl94_world
