#pragma once

#include <cstdint>

namespace nhl94_world {

// RGB888 colour used by the world-league database.
struct Rgb888 {
    std::uint8_t r = 0;
    std::uint8_t g = 0;
    std::uint8_t b = 0;
};

// Convert 8-bit channel to the Genesis 3-bit CRAM intensity (0..7).
// Uses nearest-level rounding so 0 -> 0 and 255 -> 7.
std::uint8_t rgb8_to_genesis3(std::uint8_t channel);

// Pack RGB888 into a Sega Genesis CRAM word:
//   0000 BBB0 GGG0 RRR0
// Each channel occupies bits 1-3, 5-7, or 9-11. Bit 0 of each nibble is unused.
std::uint16_t rgb888_to_genesis_cram(Rgb888 color);
std::uint16_t rgb888_to_genesis_cram(std::uint8_t r, std::uint8_t g, std::uint8_t b);

// Inverse used by tests and debug dumps. Expands 3-bit channels back to 8-bit.
Rgb888 genesis_cram_to_rgb888(std::uint16_t cram);

// Lighten / darken an RGB colour for the three-step jersey fade NHL '94 uses.
Rgb888 shade_rgb(Rgb888 color, int delta_3bit);

}  // namespace nhl94_world
