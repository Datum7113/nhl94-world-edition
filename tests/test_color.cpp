#include "test_harness.hpp"

#include "nhl94_world/genesis_color.hpp"
#include "nhl94_world/rom_crc.hpp"

#include <cstdint>
#include <vector>

void test_color_and_crc() {
    using namespace nhl94_world;

    CHECK_EQ(rgb8_to_genesis3(0), 0);
    CHECK_EQ(rgb8_to_genesis3(255), 7);

    // Black and white pack into the documented CRAM layout 0000BBB0GGG0RRR0.
    CHECK_EQ(rgb888_to_genesis_cram(0, 0, 0), 0x0000);
    CHECK_EQ(rgb888_to_genesis_cram(255, 255, 255), 0x0EEE);

    // Pure channel colours occupy only their CRAM bits.
    CHECK_EQ(rgb888_to_genesis_cram(255, 0, 0), 0x000E);
    CHECK_EQ(rgb888_to_genesis_cram(0, 255, 0), 0x00E0);
    CHECK_EQ(rgb888_to_genesis_cram(0, 0, 255), 0x0E00);

    const auto restored = genesis_cram_to_rgb888(0x0EEE);
    CHECK_EQ(restored.r, 255);
    CHECK_EQ(restored.g, 255);
    CHECK_EQ(restored.b, 255);

    const Rgb888 lighter = shade_rgb(Rgb888{0, 0, 0}, 2);
    CHECK(rgb8_to_genesis3(lighter.r) >= 2);

    // CRC32 of "123456789" is the IEEE check value 0xCBF43926.
    const char* msg = "123456789";
    CHECK_EQ(crc32_ieee(reinterpret_cast<const std::uint8_t*>(msg), 9), 0xCBF43926u);
    CHECK_EQ(kNhl94RomSize, 0x100000u);
    CHECK_EQ(kNhl94RomCrc32, 0x9438F5DDu);
}
