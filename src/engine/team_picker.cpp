// Pre-game SDL picker for the 126 Core 7 clubs. Shown when the match was not
// locked by --home and --away. CLI flags and world_edition.ini still work.

#include "nhl94_world/nhl94_world_bridge.h"
#include "nhl94_world/utf8_text.hpp"

#include <SDL.h>

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

#ifdef _WIN32
#include <windows.h>
#endif

namespace {

// 5x7 glyphs for ASCII 32..90. Each row is five bits, high bit unused.
const unsigned char kFont[59][7] = {
    {0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00},  // space
    {0x04, 0x04, 0x04, 0x04, 0x04, 0x00, 0x04},  // !
    {0x0A, 0x0A, 0x00, 0x00, 0x00, 0x00, 0x00},  // "
    {0x0A, 0x1F, 0x0A, 0x0A, 0x1F, 0x0A, 0x00},  // #
    {0x04, 0x0F, 0x14, 0x0E, 0x05, 0x1E, 0x04},  // $
    {0x19, 0x1A, 0x02, 0x04, 0x08, 0x0B, 0x13},  // %
    {0x08, 0x14, 0x14, 0x08, 0x15, 0x12, 0x0D},  // &
    {0x04, 0x04, 0x00, 0x00, 0x00, 0x00, 0x00},  // '
    {0x02, 0x04, 0x08, 0x08, 0x08, 0x04, 0x02},  // (
    {0x08, 0x04, 0x02, 0x02, 0x02, 0x04, 0x08},  // )
    {0x00, 0x04, 0x15, 0x0E, 0x15, 0x04, 0x00},  // *
    {0x00, 0x04, 0x04, 0x1F, 0x04, 0x04, 0x00},  // +
    {0x00, 0x00, 0x00, 0x00, 0x04, 0x04, 0x08},  // ,
    {0x00, 0x00, 0x00, 0x1F, 0x00, 0x00, 0x00},  // -
    {0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x04},  // .
    {0x01, 0x02, 0x02, 0x04, 0x08, 0x08, 0x10},  // /
    {0x0E, 0x11, 0x13, 0x15, 0x19, 0x11, 0x0E},  // 0
    {0x04, 0x0C, 0x04, 0x04, 0x04, 0x04, 0x0E},  // 1
    {0x0E, 0x11, 0x01, 0x06, 0x08, 0x10, 0x1F},  // 2
    {0x1F, 0x01, 0x02, 0x06, 0x01, 0x11, 0x0E},  // 3
    {0x02, 0x06, 0x0A, 0x12, 0x1F, 0x02, 0x02},  // 4
    {0x1F, 0x10, 0x1E, 0x01, 0x01, 0x11, 0x0E},  // 5
    {0x06, 0x08, 0x10, 0x1E, 0x11, 0x11, 0x0E},  // 6
    {0x1F, 0x01, 0x02, 0x04, 0x08, 0x08, 0x08},  // 7
    {0x0E, 0x11, 0x11, 0x0E, 0x11, 0x11, 0x0E},  // 8
    {0x0E, 0x11, 0x11, 0x0F, 0x01, 0x02, 0x0C},  // 9
    {0x00, 0x04, 0x00, 0x00, 0x04, 0x00, 0x00},  // :
    {0x00, 0x04, 0x00, 0x00, 0x04, 0x04, 0x08},  // ;
    {0x02, 0x04, 0x08, 0x10, 0x08, 0x04, 0x02},  // <
    {0x00, 0x00, 0x1F, 0x00, 0x1F, 0x00, 0x00},  // =
    {0x08, 0x04, 0x02, 0x01, 0x02, 0x04, 0x08},  // >
    {0x0E, 0x11, 0x01, 0x02, 0x04, 0x00, 0x04},  // ?
    {0x0E, 0x11, 0x17, 0x15, 0x17, 0x10, 0x0E},  // @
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
};

enum class Accent {
    None,
    Grave,
    Acute,
    Circ,
    Tilde,
    Diaeresis,
    Ring,
    Caron,
    Macron,
    Breve,
    DoubleAcute,
    Dot
};
enum class Below { None, Cedilla, Ogonek };
enum class Stroke { None, Slash, Bar };

struct GlyphSpec {
    char base = '?';
    Accent accent = Accent::None;
    Below below = Below::None;
    Stroke stroke = Stroke::None;
    bool custom = false;
};

void plot(SDL_Renderer* renderer, int x, int y, int col, int row, int scale) {
    SDL_Rect pixel{x + col * scale, y + row * scale, scale, scale};
    SDL_RenderFillRect(renderer, &pixel);
}

void draw_bits(SDL_Renderer* renderer, int x, int y, const unsigned char* rows, int row_count,
               int scale) {
    for (int row = 0; row < row_count; ++row) {
        for (int col = 0; col < 5; ++col) {
            if (rows[row] & (1u << (4 - col))) {
                plot(renderer, x, y, col, row, scale);
            }
        }
    }
}

void accent_bits(Accent accent, unsigned char rows[2]) {
    rows[0] = 0;
    rows[1] = 0;
    switch (accent) {
        case Accent::Grave:
            rows[0] = 0x08;
            rows[1] = 0x04;
            break;
        case Accent::Acute:
            rows[0] = 0x02;
            rows[1] = 0x04;
            break;
        case Accent::Circ:
            rows[0] = 0x04;
            rows[1] = 0x0A;
            break;
        case Accent::Tilde:
            rows[0] = 0x0A;
            rows[1] = 0x14;
            break;
        case Accent::Diaeresis:
            rows[0] = 0x0A;
            break;
        case Accent::Ring:
            rows[0] = 0x04;
            rows[1] = 0x0A;
            break;
        case Accent::Caron:
            rows[0] = 0x0A;
            rows[1] = 0x04;
            break;
        case Accent::Macron:
            rows[0] = 0x0E;
            break;
        case Accent::Breve:
            rows[0] = 0x11;
            rows[1] = 0x0E;
            break;
        case Accent::DoubleAcute:
            rows[0] = 0x0A;
            rows[1] = 0x14;
            break;
        case Accent::Dot:
            rows[0] = 0x04;
            break;
        case Accent::None:
            break;
    }
}

void below_bits(Below below, unsigned char rows[2]) {
    rows[0] = 0;
    rows[1] = 0;
    if (below == Below::Cedilla) {
        rows[0] = 0x04;
        rows[1] = 0x08;
    } else if (below == Below::Ogonek) {
        rows[0] = 0x04;
        rows[1] = 0x06;
    }
}

bool spec_for(std::uint32_t cp, GlyphSpec& spec) {
    spec = GlyphSpec{};
    if (cp >= 32 && cp <= 90) {
        spec.base = static_cast<char>(cp);
        return true;
    }
    auto letter = [&](char base, Accent accent = Accent::None, Below below = Below::None,
                      Stroke stroke = Stroke::None) {
        spec.base = base;
        spec.accent = accent;
        spec.below = below;
        spec.stroke = stroke;
        return true;
    };
    switch (cp) {
        case 0xC0:
            return letter('A', Accent::Grave);
        case 0xC1:
            return letter('A', Accent::Acute);
        case 0xC2:
            return letter('A', Accent::Circ);
        case 0xC3:
            return letter('A', Accent::Tilde);
        case 0xC4:
            return letter('A', Accent::Diaeresis);
        case 0xC5:
            return letter('A', Accent::Ring);
        case 0xC7:
            return letter('C', Accent::None, Below::Cedilla);
        case 0xC8:
            return letter('E', Accent::Grave);
        case 0xC9:
            return letter('E', Accent::Acute);
        case 0xCA:
            return letter('E', Accent::Circ);
        case 0xCB:
            return letter('E', Accent::Diaeresis);
        case 0xCC:
            return letter('I', Accent::Grave);
        case 0xCD:
            return letter('I', Accent::Acute);
        case 0xCE:
            return letter('I', Accent::Circ);
        case 0xCF:
            return letter('I', Accent::Diaeresis);
        case 0xD0:
            return letter('D', Accent::None, Below::None, Stroke::Bar);
        case 0xD1:
            return letter('N', Accent::Tilde);
        case 0xD2:
            return letter('O', Accent::Grave);
        case 0xD3:
            return letter('O', Accent::Acute);
        case 0xD4:
            return letter('O', Accent::Circ);
        case 0xD5:
            return letter('O', Accent::Tilde);
        case 0xD6:
            return letter('O', Accent::Diaeresis);
        case 0xD8:
            return letter('O', Accent::None, Below::None, Stroke::Slash);
        case 0xD9:
            return letter('U', Accent::Grave);
        case 0xDA:
            return letter('U', Accent::Acute);
        case 0xDB:
            return letter('U', Accent::Circ);
        case 0xDC:
            return letter('U', Accent::Diaeresis);
        case 0xDD:
            return letter('Y', Accent::Acute);
        case 0xDE:
            spec.custom = true;
            spec.base = 'P';
            return true;
        case 0x100:
            return letter('A', Accent::Macron);
        case 0x102:
            return letter('A', Accent::Breve);
        case 0x104:
            return letter('A', Accent::None, Below::Ogonek);
        case 0x106:
            return letter('C', Accent::Acute);
        case 0x108:
            return letter('C', Accent::Circ);
        case 0x10A:
            return letter('C', Accent::Dot);
        case 0x10C:
            return letter('C', Accent::Caron);
        case 0x10E:
            return letter('D', Accent::Caron);
        case 0x110:
            return letter('D', Accent::None, Below::None, Stroke::Bar);
        case 0x112:
            return letter('E', Accent::Macron);
        case 0x114:
            return letter('E', Accent::Breve);
        case 0x116:
            return letter('E', Accent::Dot);
        case 0x118:
            return letter('E', Accent::None, Below::Ogonek);
        case 0x11A:
            return letter('E', Accent::Caron);
        case 0x11C:
            return letter('G', Accent::Circ);
        case 0x11E:
            return letter('G', Accent::Breve);
        case 0x120:
            return letter('G', Accent::Dot);
        case 0x122:
            return letter('G', Accent::None, Below::Cedilla);
        case 0x124:
            return letter('H', Accent::Circ);
        case 0x126:
            return letter('H', Accent::None, Below::None, Stroke::Bar);
        case 0x128:
            return letter('I', Accent::Tilde);
        case 0x12A:
            return letter('I', Accent::Macron);
        case 0x12C:
            return letter('I', Accent::Breve);
        case 0x12E:
            return letter('I', Accent::None, Below::Ogonek);
        case 0x130:
            return letter('I', Accent::Dot);
        case 0x134:
            return letter('J', Accent::Circ);
        case 0x136:
            return letter('K', Accent::None, Below::Cedilla);
        case 0x139:
            return letter('L', Accent::Acute);
        case 0x13B:
            return letter('L', Accent::None, Below::Cedilla);
        case 0x13D:
            return letter('L', Accent::Caron);
        case 0x13F:
            return letter('L', Accent::Dot);
        case 0x141:
            return letter('L', Accent::None, Below::None, Stroke::Slash);
        case 0x143:
            return letter('N', Accent::Acute);
        case 0x145:
            return letter('N', Accent::None, Below::Cedilla);
        case 0x147:
            return letter('N', Accent::Caron);
        case 0x14A:
            spec.custom = true;
            spec.base = 'N';
            return true;
        case 0x14C:
            return letter('O', Accent::Macron);
        case 0x14E:
            return letter('O', Accent::Breve);
        case 0x150:
            return letter('O', Accent::DoubleAcute);
        case 0x154:
            return letter('R', Accent::Acute);
        case 0x156:
            return letter('R', Accent::None, Below::Cedilla);
        case 0x158:
            return letter('R', Accent::Caron);
        case 0x15A:
            return letter('S', Accent::Acute);
        case 0x15C:
            return letter('S', Accent::Circ);
        case 0x15E:
            return letter('S', Accent::None, Below::Cedilla);
        case 0x160:
            return letter('S', Accent::Caron);
        case 0x162:
            return letter('T', Accent::None, Below::Cedilla);
        case 0x164:
            return letter('T', Accent::Caron);
        case 0x166:
            return letter('T', Accent::None, Below::None, Stroke::Bar);
        case 0x168:
            return letter('U', Accent::Tilde);
        case 0x16A:
            return letter('U', Accent::Macron);
        case 0x16C:
            return letter('U', Accent::Breve);
        case 0x16E:
            return letter('U', Accent::Ring);
        case 0x170:
            return letter('U', Accent::DoubleAcute);
        case 0x172:
            return letter('U', Accent::None, Below::Ogonek);
        case 0x174:
            return letter('W', Accent::Circ);
        case 0x176:
            return letter('Y', Accent::Circ);
        case 0x178:
            return letter('Y', Accent::Diaeresis);
        case 0x179:
            return letter('Z', Accent::Acute);
        case 0x17B:
            return letter('Z', Accent::Dot);
        case 0x17D:
            return letter('Z', Accent::Caron);
        default:
            return false;
    }
}

void draw_custom(SDL_Renderer* renderer, int x, int y, char kind, int scale) {
    if (kind == 'P') {
        // Thorn: stem rises above a P bowl.
        const unsigned char rows[7] = {0x10, 0x10, 0x1E, 0x11, 0x1E, 0x10, 0x10};
        draw_bits(renderer, x, y, rows, 7, scale);
        return;
    }
    // Eng: N with a descending right stem.
    const unsigned char* glyph = kFont['N' - 32];
    draw_bits(renderer, x, y, glyph, 7, scale);
    plot(renderer, x, y, 4, 6, scale);
}

void draw_codepoint(SDL_Renderer* renderer, int x, int y, std::uint32_t cp, int scale) {
    GlyphSpec spec;
    if (!spec_for(cp, spec)) {
        spec.base = '?';
    }
    if (spec.custom) {
        draw_custom(renderer, x, y, spec.base, scale);
        return;
    }
    const unsigned char* glyph = kFont[spec.base - 32];
    draw_bits(renderer, x, y, glyph, 7, scale);
    if (spec.accent != Accent::None) {
        unsigned char rows[2];
        accent_bits(spec.accent, rows);
        draw_bits(renderer, x, y - 2 * scale, rows, 2, scale);
    }
    if (spec.below != Below::None) {
        unsigned char rows[2];
        below_bits(spec.below, rows);
        draw_bits(renderer, x, y + 7 * scale, rows, 2, scale);
    }
    if (spec.stroke == Stroke::Slash) {
        plot(renderer, x, y, 1, 1, scale);
        plot(renderer, x, y, 2, 3, scale);
        plot(renderer, x, y, 3, 5, scale);
    } else if (spec.stroke == Stroke::Bar) {
        plot(renderer, x, y, 0, 3, scale);
        plot(renderer, x, y, 1, 3, scale);
        plot(renderer, x, y, 2, 3, scale);
    }
}

void draw_text(SDL_Renderer* renderer, int x, int y, const char* text, int scale) {
    const std::vector<std::uint32_t> glyphs =
        nhl94_world::picker_draw_codepoints(text ? text : "");
    for (std::uint32_t cp : glyphs) {
        draw_codepoint(renderer, x, y, cp, scale);
        x += 6 * scale;
    }
}

int find_league(const char* id) {
    const int count = nhl94_world_picker_league_count();
    for (int i = 0; i < count; ++i) {
        if (std::strcmp(nhl94_world_picker_league_id(i), id) == 0) {
            return i;
        }
    }
    return 0;
}

int find_club(int league, const char* abbrev) {
    const int count = nhl94_world_picker_club_count(league);
    for (int i = 0; i < count; ++i) {
        if (std::strcmp(nhl94_world_picker_club_abbrev(league, i), abbrev) == 0) {
            return i;
        }
    }
    return 0;
}

void write_ppm(const char* path, SDL_Renderer* renderer, int width, int height) {
    std::vector<unsigned char> pixels(static_cast<std::size_t>(width * height * 4));
    if (SDL_RenderReadPixels(renderer, nullptr, SDL_PIXELFORMAT_ARGB8888, pixels.data(),
                             width * 4) != 0) {
        return;
    }
    FILE* file = std::fopen(path, "wb");
    if (!file) {
        return;
    }
    std::fprintf(file, "P6\n%d %d\n255\n", width, height);
    for (int i = 0; i < width * height; ++i) {
        const unsigned char* px = pixels.data() + i * 4;
        // ARGB8888 little-endian memory order is B, G, R, A.
        std::fputc(px[2], file);
        std::fputc(px[1], file);
        std::fputc(px[0], file);
    }
    std::fclose(file);
}

}  // namespace

extern "C" void nhl94_world_draw_text(void* renderer, int x, int y, const char* text, int scale) {
    draw_text(static_cast<SDL_Renderer*>(renderer), x, y, text, scale);
}

extern "C" void nhl94_world_write_ppm(const char* path, void* renderer, int width, int height) {
    write_ppm(path, static_cast<SDL_Renderer*>(renderer), width, height);
}

extern "C" int nhl94_world_run_team_picker(void) {
#ifdef _WIN32
    SetConsoleOutputCP(CP_UTF8);
    SetConsoleCP(CP_UTF8);
#endif
    char err[512];
    if (!nhl94_world_prepare_picker(err, (int)sizeof(err))) {
        std::fprintf(stderr, "world edition: picker could not load clubs: %s\n", err);
        return 0;
    }

    char home_league[16];
    char home[8];
    char away_league[16];
    char away[8];
    char rating[16];
    nhl94_world_picker_current(home_league, sizeof(home_league), home, sizeof(home), away_league,
                               sizeof(away_league), away, sizeof(away), rating, sizeof(rating));

    int home_league_i = find_league(home_league);
    int away_league_i = find_league(away_league);
    int home_club = find_club(home_league_i, home);
    int away_club = find_club(away_league_i, away);
    int rating_i = std::strcmp(rating, "arcade") == 0 ? 1 : 0;
    int step = 0;
    int cursor = 0;
    if (const char* shot_league = std::getenv("NHL94_PICKER_HOME_LEAGUE")) {
        if (shot_league[0]) {
            home_league_i = find_league(shot_league);
            home_club = 0;
        }
    }

    if (SDL_InitSubSystem(SDL_INIT_VIDEO | SDL_INIT_EVENTS) != 0) {
        std::fprintf(stderr, "world edition: picker SDL init failed: %s\n", SDL_GetError());
        return 0;
    }
    SDL_Window* window = SDL_CreateWindow("NHL '94 World Edition", SDL_WINDOWPOS_CENTERED,
                                          SDL_WINDOWPOS_CENTERED, 760, 520, SDL_WINDOW_SHOWN);
    if (!window) {
        std::fprintf(stderr, "world edition: picker window failed: %s\n", SDL_GetError());
        return 0;
    }
    SDL_Renderer* renderer = SDL_CreateRenderer(window, -1, SDL_RENDERER_ACCELERATED);
    if (!renderer) {
        renderer = SDL_CreateRenderer(window, -1, SDL_RENDERER_SOFTWARE);
    }
    if (!renderer) {
        std::fprintf(stderr, "world edition: picker renderer failed: %s\n", SDL_GetError());
        SDL_DestroyWindow(window);
        return 0;
    }

    const char* titles[] = {"HOME LEAGUE", "HOME CLUB", "AWAY LEAGUE", "AWAY CLUB",
                            "RATING MODE", "START MATCH"};
    bool done = false;
    bool accepted = false;
    const bool automatic = std::getenv("NHL94_PICKER_AUTO") != nullptr;
    bool shot_saved = false;

    auto row_count = [&]() {
        if (step == 0 || step == 2) {
            return nhl94_world_picker_league_count();
        }
        if (step == 1) {
            return nhl94_world_picker_club_count(home_league_i);
        }
        if (step == 3) {
            return nhl94_world_picker_club_count(away_league_i);
        }
        if (step == 4) {
            return 2;
        }
        return 1;
    };
    auto sync_cursor = [&]() {
        if (step == 0) {
            cursor = home_league_i;
        } else if (step == 1) {
            cursor = home_club;
        } else if (step == 2) {
            cursor = away_league_i;
        } else if (step == 3) {
            cursor = away_club;
        } else if (step == 4) {
            cursor = rating_i;
        } else {
            cursor = 0;
        }
    };
    sync_cursor();

    while (!done) {
        SDL_Event event;
        while (SDL_PollEvent(&event)) {
            if (event.type == SDL_QUIT) {
                done = true;
                accepted = false;
            } else if (event.type == SDL_KEYDOWN) {
                const SDL_Keycode key = event.key.keysym.sym;
                const int rows = row_count();
                if (key == SDLK_ESCAPE) {
                    if (step == 0) {
                        done = true;
                        accepted = false;
                    } else {
                        --step;
                        sync_cursor();
                    }
                } else if (key == SDLK_UP && rows > 0) {
                    cursor = (cursor + rows - 1) % rows;
                } else if (key == SDLK_DOWN && rows > 0) {
                    cursor = (cursor + 1) % rows;
                } else if (key == SDLK_RETURN || key == SDLK_KP_ENTER) {
                    if (step == 0) {
                        home_league_i = cursor;
                        home_club = 0;
                        step = 1;
                        sync_cursor();
                    } else if (step == 1) {
                        home_club = cursor;
                        step = 2;
                        sync_cursor();
                    } else if (step == 2) {
                        away_league_i = cursor;
                        away_club = 0;
                        step = 3;
                        sync_cursor();
                    } else if (step == 3) {
                        away_club = cursor;
                        step = 4;
                        sync_cursor();
                    } else if (step == 4) {
                        rating_i = cursor;
                        step = 5;
                        sync_cursor();
                    } else {
                        accepted = true;
                        done = true;
                    }
                }
            }
        }

        SDL_SetRenderDrawColor(renderer, 12, 28, 48, 255);
        SDL_RenderClear(renderer);
        SDL_SetRenderDrawColor(renderer, 230, 236, 242, 255);
        draw_text(renderer, 24, 18, "NHL 94 WORLD EDITION", 3);
        draw_text(renderer, 24, 52, titles[step], 2);
        draw_text(renderer, 24, 78, "UP DOWN MOVE   ENTER SELECT   ESC BACK", 2);

        const int rows = row_count();
        const int visible = 14;
        int first = cursor - visible / 2;
        if (first < 0) {
            first = 0;
        }
        if (first + visible > rows) {
            first = rows > visible ? rows - visible : 0;
        }
        for (int i = 0; i < visible && first + i < rows; ++i) {
            const int index = first + i;
            const char* label = "";
            if (step == 0 || step == 2) {
                label = nhl94_world_picker_league_name(index);
            } else if (step == 1) {
                label = nhl94_world_picker_club_label(home_league_i, index);
            } else if (step == 3) {
                label = nhl94_world_picker_club_label(away_league_i, index);
            } else if (step == 4) {
                label = index == 0 ? "WORLD" : "ARCADE";
            } else {
                label = "ENTER STARTS THE MATCH";
            }
            if (index == cursor) {
                SDL_SetRenderDrawColor(renderer, 36, 84, 140, 255);
                SDL_Rect bar{16, 112 + i * 26, 728, 24};
                SDL_RenderFillRect(renderer, &bar);
                SDL_SetRenderDrawColor(renderer, 255, 255, 255, 255);
            } else {
                SDL_SetRenderDrawColor(renderer, 196, 210, 224, 255);
            }
            draw_text(renderer, 28, 116 + i * 26, label, 2);
        }

        char summary[160];
        std::snprintf(summary, sizeof(summary), "HOME %s %s    AWAY %s %s    %s",
                      nhl94_world_picker_league_id(home_league_i),
                      nhl94_world_picker_club_abbrev(home_league_i, home_club),
                      nhl94_world_picker_league_id(away_league_i),
                      nhl94_world_picker_club_abbrev(away_league_i, away_club),
                      rating_i == 0 ? "WORLD" : "ARCADE");
        SDL_SetRenderDrawColor(renderer, 180, 200, 160, 255);
        draw_text(renderer, 24, 488, summary, 2);
        SDL_RenderPresent(renderer);

        if (!shot_saved) {
            const char* shot = std::getenv("NHL94_PICKER_SHOT");
            if (shot && shot[0]) {
                write_ppm(shot, renderer, 760, 520);
            }
            shot_saved = true;
        }
        if (automatic) {
            const char* club_shot = std::getenv("NHL94_PICKER_CLUB_SHOT");
            if (club_shot && club_shot[0] && step == 0) {
                step = 1;
                sync_cursor();
                continue;
            }
            if (club_shot && club_shot[0] && step == 1) {
                write_ppm(club_shot, renderer, 760, 520);
            }
            accepted = true;
            done = true;
        }
        SDL_Delay(16);
    }

    SDL_DestroyRenderer(renderer);
    SDL_DestroyWindow(window);

    if (!accepted) {
        std::fprintf(stderr, "world edition: picker cancelled\n");
        return 0;
    }
    if (!nhl94_world_apply_picked_match(
            nhl94_world_picker_league_id(home_league_i),
            nhl94_world_picker_club_abbrev(home_league_i, home_club),
            nhl94_world_picker_league_id(away_league_i),
            nhl94_world_picker_club_abbrev(away_league_i, away_club),
            rating_i == 0 ? "world" : "arcade", err, (int)sizeof(err))) {
        std::fprintf(stderr, "world edition: %s\n", err);
        return 0;
    }
    std::fprintf(stderr, "world edition: picker selected %s %s vs %s %s (%s)\n",
                 nhl94_world_picker_league_id(home_league_i),
                 nhl94_world_picker_club_abbrev(home_league_i, home_club),
                 nhl94_world_picker_league_id(away_league_i),
                 nhl94_world_picker_club_abbrev(away_league_i, away_club),
                 rating_i == 0 ? "world" : "arcade");
    return 1;
}
