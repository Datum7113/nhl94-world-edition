#pragma once

#include <cstddef>
#include <cstdint>

namespace nhl94_world {

// IEEE CRC-32 (ISO 3309 / ITU-T V.42), matching the usual ROM dump CRC32.
std::uint32_t crc32_ieee(const std::uint8_t* data, std::size_t size);

// USA/EU NHL Hockey '94 cartridge identity used by NHL94Recomp.
inline constexpr std::uint32_t kNhl94RomSize = 0x100000u;
inline constexpr std::uint32_t kNhl94RomCrc32 = 0x9438F5DDu;

}  // namespace nhl94_world
