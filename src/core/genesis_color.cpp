#include "nhl94_world/genesis_color.hpp"

#include <algorithm>

namespace nhl94_world {

std::uint8_t rgb8_to_genesis3(std::uint8_t channel) {
    // Map 0..255 onto 0..7 with rounding to nearest bucket.
    return static_cast<std::uint8_t>((static_cast<unsigned>(channel) * 7u + 127u) / 255u);
}

std::uint16_t rgb888_to_genesis_cram(std::uint8_t r, std::uint8_t g, std::uint8_t b) {
    const std::uint16_t r3 = rgb8_to_genesis3(r);
    const std::uint16_t g3 = rgb8_to_genesis3(g);
    const std::uint16_t b3 = rgb8_to_genesis3(b);
    // 0000 BBB0 GGG0 RRR0
    return static_cast<std::uint16_t>((b3 << 9) | (g3 << 5) | (r3 << 1));
}

std::uint16_t rgb888_to_genesis_cram(Rgb888 color) {
    return rgb888_to_genesis_cram(color.r, color.g, color.b);
}

Rgb888 genesis_cram_to_rgb888(std::uint16_t cram) {
    const std::uint8_t r3 = static_cast<std::uint8_t>((cram >> 1) & 0x7u);
    const std::uint8_t g3 = static_cast<std::uint8_t>((cram >> 5) & 0x7u);
    const std::uint8_t b3 = static_cast<std::uint8_t>((cram >> 9) & 0x7u);
    auto expand = [](std::uint8_t v3) -> std::uint8_t {
        return static_cast<std::uint8_t>((static_cast<unsigned>(v3) * 255u + 3u) / 7u);
    };
    return Rgb888{expand(r3), expand(g3), expand(b3)};
}

Rgb888 shade_rgb(Rgb888 color, int delta_3bit) {
    auto shade_channel = [delta_3bit](std::uint8_t channel) -> std::uint8_t {
        int v = static_cast<int>(rgb8_to_genesis3(channel)) + delta_3bit;
        v = std::max(0, std::min(7, v));
        return static_cast<std::uint8_t>((static_cast<unsigned>(v) * 255u + 3u) / 7u);
    };
    return Rgb888{shade_channel(color.r), shade_channel(color.g), shade_channel(color.b)};
}

}  // namespace nhl94_world
