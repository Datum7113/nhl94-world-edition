// Runtime hide of the 1994 center-ice logo and the slot banners.
// The logo loader at $0FEA52 and the banner builder at $016D18 index the
// original team slot, so injected clubs still receive Anaheim/Boston art.
// This file rewrites the tiles the game already uploaded. It does not
// patch ROM bytes.

#include "nhl94_world/nhl94_rink_art.h"

#include "nhl94_world/club_logo.hpp"
#include "nhl94_world/nhl94_rom.hpp"
#include "nhl94_world/nhl94_world_bridge.h"

extern "C" {
#include "genesis_runtime.h"
#include "genesis_machine.h"
}

#include <cstdint>
#include <cstring>
#include <string>

namespace {

constexpr uint32_t kLogoTileEndWram = 0xB020u;
constexpr uint32_t kBannerTileBaseWram = 0xB022u;
constexpr int kLogoTiles = 24;
constexpr int kBannerTiles = 22;
constexpr int kBannerWidth = 88;
constexpr int kBannerHeight = 16;
constexpr uint8_t kTopFill = 7;
// Banner tiles are uploaded on CRAM line 1. That line has black at index 7,
// but no white, and indices 5 and 10 are the 1994 team banner colors.
// Line 0 is the pre-game UI line: index 4 is black and index 1 is white.
// Lines 2 and 3 are the uniform lines, so the banners do not use them.
constexpr uint16_t kBannerPalette = 0;
constexpr uint8_t kBannerBlack = 4;
constexpr uint8_t kBannerWhite = 1;

uint16_t ram16(uint32_t addr) {
    return static_cast<uint16_t>((g_ram[addr] << 8) | g_ram[addr + 1]);
}

uint32_t ram32(uint32_t addr) {
    return (static_cast<uint32_t>(g_ram[addr]) << 24) |
           (static_cast<uint32_t>(g_ram[addr + 1]) << 16) |
           (static_cast<uint32_t>(g_ram[addr + 2]) << 8) | static_cast<uint32_t>(g_ram[addr + 3]);
}

uint16_t rom16(uint32_t addr) {
    addr &= 0x3FFFFFu;
    return static_cast<uint16_t>((g_rom[addr] << 8) | g_rom[addr + 1]);
}

uint8_t* vram() {
    return g_machine.vdp.vram;
}

uint16_t vram16(uint32_t addr) {
    const uint8_t* mem = vram();
    return static_cast<uint16_t>((mem[addr] << 8) | mem[addr + 1]);
}

void write_vram16(uint32_t addr, uint16_t value) {
    uint8_t* mem = vram();
    mem[addr] = static_cast<uint8_t>(value >> 8);
    mem[addr + 1] = static_cast<uint8_t>(value & 0xFF);
}

uint32_t plane_b_base() {
    return static_cast<uint32_t>(g_machine.vdp.reg[4] & 0x07u) << 13;
}

uint32_t sprite_base() {
    return static_cast<uint32_t>(g_machine.vdp.reg[5] & 0x7Fu) << 9;
}

bool tile_is_blank(uint16_t tile) {
    const uint8_t* mem = vram() + static_cast<uint32_t>(tile & 0x7FFu) * 32u;
    for (int i = 0; i < 32; ++i) {
        if (mem[i] != 0) {
            return false;
        }
    }
    return true;
}

void blank_tile(uint16_t tile) {
    std::memset(vram() + static_cast<uint32_t>(tile & 0x7FFu) * 32u, 0, 32);
}

uint8_t tile_pixel(uint16_t tile, int x, int y) {
    const uint8_t packed = vram()[static_cast<uint32_t>(tile & 0x7FFu) * 32u + static_cast<uint32_t>(y) * 4u +
                                  static_cast<uint32_t>(x / 2)];
    return (x & 1) ? static_cast<uint8_t>(packed & 0x0F) : static_cast<uint8_t>(packed >> 4);
}

void set_tile_pixel(uint16_t tile, int x, int y, uint8_t color) {
    uint8_t& packed =
        vram()[static_cast<uint32_t>(tile & 0x7FFu) * 32u + static_cast<uint32_t>(y) * 4u + static_cast<uint32_t>(x / 2)];
    if (x & 1) {
        packed = static_cast<uint8_t>((packed & 0xF0) | (color & 0x0F));
    } else {
        packed = static_cast<uint8_t>((packed & 0x0F) | ((color & 0x0F) << 4));
    }
}

// 5x7 capitals, bit 4 is the left pixel. Index 0 is unused.
const uint8_t kGlyph[36][7] = {
    {0x0E, 0x11, 0x11, 0x1F, 0x11, 0x11, 0x11},  // A
    {0x1E, 0x11, 0x11, 0x1E, 0x11, 0x11, 0x1E},  // B
    {0x0E, 0x11, 0x10, 0x10, 0x10, 0x11, 0x0E},  // C
    {0x1E, 0x11, 0x11, 0x11, 0x11, 0x11, 0x1E},  // D
    {0x1F, 0x10, 0x10, 0x1E, 0x10, 0x10, 0x1F},  // E
    {0x1F, 0x10, 0x10, 0x1E, 0x10, 0x10, 0x10},  // F
    {0x0E, 0x11, 0x10, 0x17, 0x11, 0x11, 0x0E},  // G
    {0x11, 0x11, 0x11, 0x1F, 0x11, 0x11, 0x11},  // H
    {0x0E, 0x04, 0x04, 0x04, 0x04, 0x04, 0x0E},  // I
    {0x01, 0x01, 0x01, 0x01, 0x11, 0x11, 0x0E},  // J
    {0x11, 0x12, 0x14, 0x18, 0x14, 0x12, 0x11},  // K
    {0x10, 0x10, 0x10, 0x10, 0x10, 0x10, 0x1F},  // L
    {0x11, 0x1B, 0x15, 0x15, 0x11, 0x11, 0x11},  // M
    {0x11, 0x19, 0x15, 0x13, 0x11, 0x11, 0x11},  // N
    {0x0E, 0x11, 0x11, 0x11, 0x11, 0x11, 0x0E},  // O
    {0x1E, 0x11, 0x11, 0x1E, 0x10, 0x10, 0x10},  // P
    {0x0E, 0x11, 0x11, 0x11, 0x15, 0x12, 0x0D},  // Q
    {0x1E, 0x11, 0x11, 0x1E, 0x14, 0x12, 0x11},  // R
    {0x0E, 0x11, 0x10, 0x0E, 0x01, 0x11, 0x0E},  // S
    {0x1F, 0x04, 0x04, 0x04, 0x04, 0x04, 0x04},  // T
    {0x11, 0x11, 0x11, 0x11, 0x11, 0x11, 0x0E},  // U
    {0x11, 0x11, 0x11, 0x11, 0x11, 0x0A, 0x04},  // V
    {0x11, 0x11, 0x11, 0x15, 0x15, 0x1B, 0x11},  // W
    {0x11, 0x11, 0x0A, 0x04, 0x0A, 0x11, 0x11},  // X
    {0x11, 0x11, 0x0A, 0x04, 0x04, 0x04, 0x04},  // Y
    {0x1F, 0x01, 0x02, 0x04, 0x08, 0x10, 0x1F},  // Z
    {0x0E, 0x11, 0x13, 0x15, 0x19, 0x11, 0x0E},  // 0
    {0x04, 0x0C, 0x04, 0x04, 0x04, 0x04, 0x0E},  // 1
    {0x0E, 0x11, 0x01, 0x06, 0x08, 0x10, 0x1F},  // 2
    {0x1E, 0x01, 0x01, 0x0E, 0x01, 0x01, 0x1E},  // 3
    {0x02, 0x06, 0x0A, 0x12, 0x1F, 0x02, 0x02},  // 4
    {0x1F, 0x10, 0x1E, 0x01, 0x01, 0x11, 0x0E},  // 5
    {0x0E, 0x10, 0x10, 0x1E, 0x11, 0x11, 0x0E},  // 6
    {0x1F, 0x01, 0x02, 0x04, 0x08, 0x08, 0x08},  // 7
    {0x0E, 0x11, 0x11, 0x0E, 0x11, 0x11, 0x0E},  // 8
    {0x0E, 0x11, 0x11, 0x0F, 0x01, 0x01, 0x0E},  // 9
};

int glyph_index(char ch) {
    if (ch >= 'A' && ch <= 'Z') {
        return ch - 'A';
    }
    if (ch >= '0' && ch <= '9') {
        return 26 + (ch - '0');
    }
    return -1;
}

std::string banner_label(const std::string& city, const std::string& abbrev) {
    std::string label;
    label.reserve(city.size());
    for (unsigned char ch : city) {
        if (ch >= 'a' && ch <= 'z') {
            label.push_back(static_cast<char>(ch - 'a' + 'A'));
        } else if ((ch >= 'A' && ch <= 'Z') || (ch >= '0' && ch <= '9') || ch == ' ' || ch == '.' ||
                   ch == '-') {
            label.push_back(static_cast<char>(ch));
        }
    }
    while (!label.empty() && label.back() == ' ') {
        label.pop_back();
    }
    // 5-pixel glyphs, no gap. The banner interior is 80 pixels wide.
    if (label.empty() || static_cast<int>(label.size()) * 5 > 80) {
        label.clear();
        for (unsigned char ch : abbrev) {
            if (ch >= 'a' && ch <= 'z') {
                label.push_back(static_cast<char>(ch - 'a' + 'A'));
            } else if (ch >= 'A' && ch <= 'Z') {
                label.push_back(static_cast<char>(ch));
            }
        }
    }
    return label;
}

bool read_team_names(uint32_t record, std::string& city, std::string& abbrev) {
    const uint32_t block = ram32(record + nhl94_world::kTeamRecordDataPtr) & 0x3FFFFFu;
    if (block + 6 > 0x400000u) {
        return false;
    }
    uint32_t cursor = block + rom16(block + 4);
    auto read_name = [&](std::string& out) -> bool {
        if (cursor + 2 > 0x400000u) {
            return false;
        }
        const uint16_t length = rom16(cursor);
        if (length < 2 || cursor + length > 0x400000u) {
            return false;
        }
        out.assign(reinterpret_cast<const char*>(g_rom + cursor + 2), length - 2);
        while (!out.empty() && out.back() == '\0') {
            out.pop_back();
        }
        cursor += length;
        return true;
    };
    return read_name(city) && read_name(abbrev);
}

void decode_banner(uint16_t base, uint8_t pixels[kBannerHeight][kBannerWidth]) {
    for (int ty = 0; ty < 2; ++ty) {
        for (int tx = 0; tx < 11; ++tx) {
            const uint16_t tile = static_cast<uint16_t>(base + ty * 11 + tx);
            for (int y = 0; y < 8; ++y) {
                for (int x = 0; x < 8; ++x) {
                    pixels[ty * 8 + y][tx * 8 + x] = tile_pixel(tile, x, y);
                }
            }
        }
    }
}

void encode_banner(uint16_t base, const uint8_t pixels[kBannerHeight][kBannerWidth]) {
    for (int ty = 0; ty < 2; ++ty) {
        for (int tx = 0; tx < 11; ++tx) {
            const uint16_t tile = static_cast<uint16_t>(base + ty * 11 + tx);
            for (int y = 0; y < 8; ++y) {
                for (int x = 0; x < 8; ++x) {
                    set_tile_pixel(tile, x, y, pixels[ty * 8 + y][tx * 8 + x]);
                }
            }
        }
    }
}

bool banner_signature(const uint8_t pixels[kBannerHeight][kBannerWidth]) {
    for (int x = 0; x < kBannerWidth; ++x) {
        if (pixels[0][x] != 1) {
            return false;
        }
    }
    // The bottom border is index 4, with the left corner left at index 1.
    for (int x = 1; x < kBannerWidth; ++x) {
        if (pixels[15][x] != 4) {
            return false;
        }
    }
    return pixels[2][2] == kTopFill && pixels[13][4] != 0;
}

bool plain_banner_signature(const uint8_t pixels[kBannerHeight][kBannerWidth]) {
    bool saw_white = false;
    for (int y = 0; y < kBannerHeight; ++y) {
        for (int x = 0; x < kBannerWidth; ++x) {
            const uint8_t pixel = pixels[y][x];
            if (pixel == kBannerWhite) {
                saw_white = true;
            } else if (pixel != kBannerBlack) {
                return false;
            }
        }
    }
    return saw_white;
}

void draw_plain_banner(uint8_t pixels[kBannerHeight][kBannerWidth], const std::string& label) {
    for (int y = 0; y < kBannerHeight; ++y) {
        for (int x = 0; x < kBannerWidth; ++x) {
            pixels[y][x] = kBannerBlack;
        }
    }
    if (label.empty()) {
        return;
    }
    const int width = static_cast<int>(label.size()) * 5;
    int origin = (kBannerWidth - width) / 2;
    if (origin < 0) {
        origin = 0;
    }
    const int top = (kBannerHeight - 7) / 2;
    auto plot = [&](int x, int y) {
        if (x >= 0 && x < kBannerWidth && y >= 0 && y < kBannerHeight) {
            pixels[y][x] = kBannerWhite;
        }
    };
    for (std::size_t i = 0; i < label.size(); ++i) {
        const char ch = label[i];
        const int left = origin + static_cast<int>(i) * 5;
        if (ch == '.') {
            plot(left + 2, top + 6);
            continue;
        }
        if (ch == '-') {
            for (int x = 1; x <= 3; ++x) {
                plot(left + x, top + 3);
            }
            continue;
        }
        const int glyph = glyph_index(ch);
        if (glyph < 0) {
            continue;
        }
        for (int y = 0; y < 7; ++y) {
            for (int x = 0; x < 5; ++x) {
                if (kGlyph[glyph][y] & (1u << (4 - x))) {
                    plot(left + x, top + y);
                }
            }
        }
    }
}

void use_banner_palette(uint16_t banner_base) {
    const uint32_t plane = plane_b_base();
    for (int row = 0; row < 32; ++row) {
        for (int col = 0; col < 64; ++col) {
            const uint32_t addr = plane + static_cast<uint32_t>(row * 64 + col) * 2u;
            const uint16_t word = vram16(addr);
            const uint16_t tile = static_cast<uint16_t>(word & 0x7FFu);
            if (tile < banner_base || tile >= banner_base + kBannerTiles * 2) {
                continue;
            }
            write_vram16(addr, static_cast<uint16_t>((word & 0x9FFFu) | (kBannerPalette << 13)));
        }
    }
}

bool banners_on_plane(uint16_t banner_base) {
    const uint32_t plane = plane_b_base();
    int hits = 0;
    for (int row = 0; row < 8; ++row) {
        for (int col = 0; col < 40; ++col) {
            const uint16_t tile = static_cast<uint16_t>(vram16(plane + static_cast<uint32_t>(row * 64 + col) * 2u) & 0x7FFu);
            if (tile >= banner_base && tile < banner_base + kBannerTiles * 2) {
                ++hits;
            }
        }
    }
    return hits >= 20;
}

void rewrite_banner(uint16_t base, uint32_t record, int side) {
    uint8_t pixels[kBannerHeight][kBannerWidth];
    decode_banner(base, pixels);
    if (!banner_signature(pixels) && !plain_banner_signature(pixels)) {
        return;
    }
    if (nhl94_world_try_draw_pregame_banner(side)) {
        return;
    }
    std::string city;
    std::string abbrev;
    if (!read_team_names(record, city, abbrev)) {
        return;
    }
    draw_plain_banner(pixels, banner_label(city, abbrev));
    encode_banner(base, pixels);
}

void hide_banner_logos() {
    const uint32_t table = sprite_base();
    for (int i = 0; i < 80; ++i) {
        const uint32_t entry = table + static_cast<uint32_t>(i) * 8u;
        const uint16_t y = static_cast<uint16_t>(vram16(entry) & 0x03FFu);
        const uint8_t size = vram()[entry + 2];
        const uint16_t attr = vram16(entry + 4);
        const uint16_t pal = static_cast<uint16_t>((attr >> 13) & 3u);
        // Pre-game slot logos are the two 8x16 palette-1 sprites under the banners.
        if (y != 232 || size != 0x01 || pal != 1) {
            continue;
        }
        const uint16_t tile = static_cast<uint16_t>(attr & 0x7FFu);
        blank_tile(tile);
        blank_tile(static_cast<uint16_t>(tile + 1));
    }
}

bool find_logo_block(uint16_t logo_base, int& col0, int& row0) {
    const uint32_t plane = plane_b_base();
    for (int row = 0; row < 28; ++row) {
        for (int col = 0; col < 58; ++col) {
            bool match = true;
            for (int ty = 0; ty < 4 && match; ++ty) {
                for (int tx = 0; tx < 6; ++tx) {
                    const uint16_t word =
                        vram16(plane + static_cast<uint32_t>((row + ty) * 64 + (col + tx)) * 2u);
                    if ((word & 0x7FFu) != static_cast<uint16_t>(logo_base + ty * 6 + tx)) {
                        match = false;
                        break;
                    }
                }
            }
            if (match) {
                col0 = col;
                row0 = row;
                return true;
            }
        }
    }
    return false;
}

uint16_t ice_cell_word(int col0, int row0) {
    const uint32_t plane = plane_b_base();
    const int probes[4][2] = {{col0 - 1, row0}, {col0 + 6, row0}, {col0, row0 - 1}, {col0, row0 + 4}};
    for (const auto& probe : probes) {
        if (probe[0] < 0 || probe[1] < 0 || probe[0] >= 64 || probe[1] >= 32) {
            continue;
        }
        const uint16_t word = vram16(plane + static_cast<uint32_t>(probe[1] * 64 + probe[0]) * 2u);
        if (tile_is_blank(static_cast<uint16_t>(word & 0x7FFu))) {
            return static_cast<uint16_t>(word & 0xE7FFu);
        }
    }
    return 0x007F;  // blank tile, palette 0, used only if the rink map is missing
}

void hide_center_ice_logo() {
    const uint16_t end = ram16(kLogoTileEndWram);
    if (end < kLogoTiles || end > 0x0800u) {
        return;
    }
    const uint16_t logo_base = static_cast<uint16_t>(end - kLogoTiles);
    int col0 = 0;
    int row0 = 0;
    if (!find_logo_block(logo_base, col0, row0)) {
        return;
    }
    if (nhl94_world_try_draw_center_ice_logo()) {
        return;
    }
    for (int i = 0; i < kLogoTiles; ++i) {
        blank_tile(static_cast<uint16_t>(logo_base + i));
    }
    // Point the logo cells at the surrounding ice tile and palette so a
    // home-uniform palette change cannot recolor leftover logo pixels.
    const uint16_t ice = ice_cell_word(col0, row0);
    const uint32_t plane = plane_b_base();
    for (int ty = 0; ty < 4; ++ty) {
        for (int tx = 0; tx < 6; ++tx) {
            write_vram16(plane + static_cast<uint32_t>((row0 + ty) * 64 + (col0 + tx)) * 2u, ice);
        }
    }
}

void hide_slot_banners() {
    const uint16_t banner_base = ram16(kBannerTileBaseWram);
    if (banner_base < 1 || banner_base + kBannerTiles * 2 > 0x0800u) {
        return;
    }
    // Home tiles are the first 22. The pre-game screen puts the away club
    // on the left banner and the home club on the right banner.
    rewrite_banner(banner_base, nhl94_world::kHomeTeamRecord, 0);
    rewrite_banner(static_cast<uint16_t>(banner_base + kBannerTiles), nhl94_world::kAwayTeamRecord, 1);
    if (banners_on_plane(banner_base)) {
        use_banner_palette(banner_base);
        hide_banner_logos();
    }
}

}  // namespace

extern "C" int nhl94_world_try_draw_center_ice_logo(void) {
    char league[64];
    char home[16];
    char away_league[64];
    char away[16];
    char rating[32];
    nhl94_world_picker_current(league, (int)sizeof(league), home, (int)sizeof(home), away_league,
                               (int)sizeof(away_league), away, (int)sizeof(away), rating,
                               (int)sizeof(rating));
    const char* data_dir = nhl94_world_selection_data_dir();
    if (!data_dir || !data_dir[0] || !league[0] || !home[0]) {
        return 0;
    }
    const std::string path = nhl94_world::club_logo_path(data_dir, league, home);
    nhl94_world::ClubLogoImage image;
    std::string error;
    if (!nhl94_world::load_club_logo_png(path, image, error)) {
        return 0;
    }
    // The PNG is present, but this increment leaves the rink as plain ice.
    // A later change draws image into the 24 center-ice tiles and returns 1.
    (void)image;
    return 0;
}

extern "C" int nhl94_world_try_draw_pregame_banner(int side) {
    (void)side;
    // Club colors and banner logos are not drawn in this increment.
    return 0;
}

extern "C" void nhl94_world_apply_rink_art(void) {
    if (!nhl94_world_selection_enabled() || nhl94_world_classic_menus()) {
        return;
    }
    hide_center_ice_logo();
    hide_slot_banners();
}
