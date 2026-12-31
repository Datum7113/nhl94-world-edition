// World Edition main menu and Team Menu. Drawn with the picker font.
// TODO: play the original 1994 menu music on these screens.

#include "nhl94_world/club_logo.hpp"
#include "nhl94_world/main_menu.hpp"
#include "nhl94_world/nhl94_world_bridge.h"
#include "nhl94_world/world_db.hpp"

#include <SDL.h>

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <string>

#ifdef _WIN32
#include <windows.h>
#endif

extern "C" void nhl94_world_draw_text(void* renderer, int x, int y, const char* text, int scale);
extern "C" void nhl94_world_write_ppm(const char* path, void* renderer, int width, int height);

namespace {

constexpr int kWidth = 1040;
constexpr int kHeight = 640;

int text_width(const char* text, int scale) {
    int glyphs = 0;
    if (!text) {
        return 0;
    }
    for (const unsigned char* p = reinterpret_cast<const unsigned char*>(text); *p; ++p) {
        if ((*p & 0xC0) != 0x80) {
            ++glyphs;
        }
    }
    return glyphs * 6 * scale;
}

void draw_text_right(SDL_Renderer* renderer, int right, int y, const char* text, int scale) {
    nhl94_world_draw_text(renderer, right - text_width(text, scale), y, text, scale);
}

struct LogoCache {
    std::map<std::string, SDL_Texture*> textures;
    SDL_Renderer* renderer = nullptr;

    ~LogoCache() { clear(); }

    void clear() {
        for (auto& item : textures) {
            if (item.second) {
                SDL_DestroyTexture(item.second);
            }
        }
        textures.clear();
    }

    SDL_Texture* texture_for(const std::string& league, const std::string& abbrev) {
        const std::string path =
            nhl94_world::club_logo_path(nhl94_world_selection_data_dir(), league, abbrev);
        const auto found = textures.find(path);
        if (found != textures.end()) {
            return found->second;
        }
        nhl94_world::ClubLogoImage image;
        std::string error;
        SDL_Texture* texture = nullptr;
        if (nhl94_world::load_club_logo_png(path, image, error) && image.width > 0 &&
            image.height > 0) {
            texture = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_RGBA32, SDL_TEXTUREACCESS_STATIC,
                                        image.width, image.height);
            if (texture) {
                SDL_UpdateTexture(texture, nullptr, image.rgba.data(), image.width * 4);
                SDL_SetTextureBlendMode(texture, SDL_BLENDMODE_BLEND);
            }
        }
        textures[path] = texture;
        return texture;
    }
};

int find_league_index(const char* id) {
    const int count = nhl94_world_picker_league_count();
    for (int i = 0; i < count; ++i) {
        if (std::strcmp(nhl94_world_picker_league_id(i), id) == 0) {
            return i;
        }
    }
    return 0;
}

int find_club_index(int league, const char* abbrev) {
    const int count = nhl94_world_picker_club_count(league);
    for (int i = 0; i < count; ++i) {
        if (std::strcmp(nhl94_world_picker_club_abbrev(league, i), abbrev) == 0) {
            return i;
        }
    }
    return 0;
}

void fill_rect(SDL_Renderer* renderer, int x, int y, int w, int h, Uint8 r, Uint8 g, Uint8 b) {
    SDL_SetRenderDrawColor(renderer, r, g, b, 255);
    SDL_Rect rect{x, y, w, h};
    SDL_RenderFillRect(renderer, &rect);
}

void draw_logo_slot(SDL_Renderer* renderer, LogoCache& cache, int league, int club, int x, int y,
                    int size) {
    const char* league_id = nhl94_world_picker_league_id(league);
    const char* abbrev = nhl94_world_picker_club_abbrev(league, club);
    SDL_Texture* texture = cache.texture_for(league_id, abbrev);
    if (texture) {
        SDL_Rect dst{x, y, size, size};
        SDL_RenderCopy(renderer, texture, nullptr, &dst);
        return;
    }
    unsigned char fill[3] = {20, 40, 70};
    unsigned char border[3] = {220, 220, 220};
    nhl94_world_picker_club_badge(league, club, fill, border);
    fill_rect(renderer, x, y, size, size, border[0], border[1], border[2]);
    fill_rect(renderer, x + 4, y + 4, size - 8, size - 8, fill[0], fill[1], fill[2]);
    const int text_w = static_cast<int>(std::strlen(abbrev)) * 6 * 2;
    SDL_SetRenderDrawColor(renderer, 255, 255, 255, 255);
    nhl94_world_draw_text(renderer, x + (size - text_w) / 2, y + size / 2 - 7, abbrev, 2);
}

void draw_arrow(SDL_Renderer* renderer, int x, int y, bool right) {
    SDL_SetRenderDrawColor(renderer, 236, 196, 84, 255);
    for (int i = 0; i < 7; ++i) {
        const int width = right ? i + 1 : 7 - i;
        SDL_Rect rect{right ? x : x + (7 - width), y + i, width, 1};
        SDL_RenderFillRect(renderer, &rect);
    }
}

bool open_window(const char* title, SDL_Window*& window, SDL_Renderer*& renderer) {
    if (SDL_InitSubSystem(SDL_INIT_VIDEO | SDL_INIT_EVENTS | SDL_INIT_GAMECONTROLLER) != 0) {
        std::fprintf(stderr, "world edition: menu SDL init failed: %s\n", SDL_GetError());
        return false;
    }
    window = SDL_CreateWindow(title, SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED, kWidth, kHeight,
                              SDL_WINDOW_SHOWN);
    if (!window) {
        std::fprintf(stderr, "world edition: menu window failed: %s\n", SDL_GetError());
        return false;
    }
    renderer = SDL_CreateRenderer(window, -1, SDL_RENDERER_ACCELERATED);
    if (!renderer) {
        renderer = SDL_CreateRenderer(window, -1, SDL_RENDERER_SOFTWARE);
    }
    if (!renderer) {
        std::fprintf(stderr, "world edition: menu renderer failed: %s\n", SDL_GetError());
        SDL_DestroyWindow(window);
        window = nullptr;
        return false;
    }
    return true;
}

SDL_GameController* open_pad() {
    if (SDL_NumJoysticks() > 0 && SDL_IsGameController(0)) {
        return SDL_GameControllerOpen(0);
    }
    return nullptr;
}

enum class Nav { None, Up, Down, Left, Right, Accept, Back };

Nav nav_from_event(const SDL_Event& event) {
    if (event.type == SDL_KEYDOWN && event.key.repeat == 0) {
        switch (event.key.keysym.sym) {
            case SDLK_UP:
                return Nav::Up;
            case SDLK_DOWN:
                return Nav::Down;
            case SDLK_LEFT:
                return Nav::Left;
            case SDLK_RIGHT:
                return Nav::Right;
            case SDLK_RETURN:
            case SDLK_KP_ENTER:
            case SDLK_z:
                return Nav::Accept;
            case SDLK_ESCAPE:
            case SDLK_x:
                return Nav::Back;
            default:
                return Nav::None;
        }
    }
    if (event.type == SDL_CONTROLLERBUTTONDOWN) {
        switch (event.cbutton.button) {
            case SDL_CONTROLLER_BUTTON_DPAD_UP:
                return Nav::Up;
            case SDL_CONTROLLER_BUTTON_DPAD_DOWN:
                return Nav::Down;
            case SDL_CONTROLLER_BUTTON_DPAD_LEFT:
                return Nav::Left;
            case SDL_CONTROLLER_BUTTON_DPAD_RIGHT:
                return Nav::Right;
            case SDL_CONTROLLER_BUTTON_A:
            case SDL_CONTROLLER_BUTTON_START:
                return Nav::Accept;
            case SDL_CONTROLLER_BUTTON_B:
                return Nav::Back;
            default:
                return Nav::None;
        }
    }
    return Nav::None;
}

// Team Menu: league list, then club list. The highlighted club badge sits in
// the top-right corner and updates as the cursor moves.
bool run_team_menu(bool home, std::string& league_id, std::string& abbrev) {
    SDL_Window* window = nullptr;
    SDL_Renderer* renderer = nullptr;
    if (!open_window("NHL '94 World Edition - Team Menu", window, renderer)) {
        return false;
    }
    SDL_GameController* pad = open_pad();
    LogoCache cache;
    cache.renderer = renderer;

    int league = find_league_index(league_id.c_str());
    int club = find_club_index(league, abbrev.c_str());
    int step = 0;
    int cursor = league;
    bool accepted = false;
    bool done = false;
    bool league_shot = false;
    bool club_shot = false;
    bool club_shot_moved = false;

    auto preview = [&]() {
        if (step == 0) {
            const int preview_league = cursor;
            const int preview_club =
                preview_league == league ? club : 0;
            return std::pair<int, int>(preview_league, preview_club);
        }
        return std::pair<int, int>(league, cursor);
    };

    while (!done) {
        SDL_Event event;
        while (SDL_PollEvent(&event)) {
            if (event.type == SDL_QUIT) {
                done = true;
            }
            const Nav nav = nav_from_event(event);
            const int rows = step == 0 ? nhl94_world_picker_league_count()
                                       : nhl94_world_picker_club_count(league);
            if (nav == Nav::Up && rows > 0) {
                cursor = (cursor + rows - 1) % rows;
            } else if (nav == Nav::Down && rows > 0) {
                cursor = (cursor + 1) % rows;
            } else if (nav == Nav::Back) {
                if (step == 0) {
                    done = true;
                } else {
                    step = 0;
                    cursor = league;
                }
            } else if (nav == Nav::Accept && rows > 0) {
                if (step == 0) {
                    league = cursor;
                    club = find_club_index(league, abbrev.c_str());
                    step = 1;
                    cursor = club;
                } else {
                    club = cursor;
                    league_id = nhl94_world_picker_league_id(league);
                    abbrev = nhl94_world_picker_club_abbrev(league, club);
                    accepted = true;
                    done = true;
                }
            }
        }

        fill_rect(renderer, 0, 0, kWidth, kHeight, 10, 24, 42);
        SDL_SetRenderDrawColor(renderer, 236, 236, 236, 255);
        nhl94_world_draw_text(renderer, 24, 18, "TEAM MENU", 3);
        nhl94_world_draw_text(renderer, 24, 52, home ? "TEAM 1  HOME" : "TEAM 2  AWAY", 2);
        nhl94_world_draw_text(renderer, 24, 76,
                              step == 0 ? "CHOOSE A LEAGUE" : "CHOOSE A CLUB", 2);
        nhl94_world_draw_text(renderer, 24, 100, "UP DOWN MOVE   ENTER/A SELECT   ESC/B BACK", 2);

        const auto shown = preview();
        const int logo_size = 84;
        const int logo_x = kWidth - 28 - logo_size;
        draw_logo_slot(renderer, cache, shown.first, shown.second, logo_x, 16, logo_size);
        SDL_SetRenderDrawColor(renderer, 220, 226, 232, 255);
        draw_text_right(renderer, logo_x - 16, 28,
                        nhl94_world_picker_club_name(shown.first, shown.second), 2);
        draw_text_right(renderer, logo_x - 16, 52, nhl94_world_picker_league_short(shown.first), 2);

        const int rows = step == 0 ? nhl94_world_picker_league_count()
                                   : nhl94_world_picker_club_count(league);
        const int visible = 16;
        int first = cursor - visible / 2;
        if (first < 0) {
            first = 0;
        }
        if (first + visible > rows) {
            first = rows > visible ? rows - visible : 0;
        }
        for (int i = 0; i < visible && first + i < rows; ++i) {
            const int index = first + i;
            const char* label = step == 0 ? nhl94_world_picker_league_name(index)
                                          : nhl94_world_picker_club_label(league, index);
            if (index == cursor) {
                fill_rect(renderer, 16, 132 + i * 28, kWidth - 48, 26, 36, 84, 140);
                SDL_SetRenderDrawColor(renderer, 255, 255, 255, 255);
            } else {
                SDL_SetRenderDrawColor(renderer, 196, 210, 224, 255);
            }
            nhl94_world_draw_text(renderer, 28, 136 + i * 28, label, 2);
        }
        if (rows > visible) {
            SDL_SetRenderDrawColor(renderer, 180, 196, 160, 255);
            nhl94_world_draw_text(renderer, 28, kHeight - 28, "UP/DOWN SCROLLS THE LIST", 2);
        }
        SDL_RenderPresent(renderer);

        if (step == 0 && !league_shot) {
            const char* shot = std::getenv("NHL94_MENU_LEAGUE_SHOT");
            if (shot && shot[0]) {
                nhl94_world_write_ppm(shot, renderer, kWidth, kHeight);
            }
            league_shot = true;
        }
        if (step == 1 && !club_shot) {
            const char* shot = std::getenv("NHL94_MENU_CLUB_SHOT");
            if (shot && shot[0]) {
                nhl94_world_write_ppm(shot, renderer, kWidth, kHeight);
            }
            club_shot = true;
            const char* moved = std::getenv("NHL94_MENU_CLUB_SHOT2");
            if (moved && moved[0] && rows > 0) {
                cursor = (cursor + 1) % rows;
            } else if (std::getenv("NHL94_MENU_AUTO")) {
                accepted = true;
                done = true;
            }
        } else if (step == 1 && club_shot && !club_shot_moved) {
            const char* moved = std::getenv("NHL94_MENU_CLUB_SHOT2");
            if (moved && moved[0]) {
                nhl94_world_write_ppm(moved, renderer, kWidth, kHeight);
            }
            club_shot_moved = true;
            if (std::getenv("NHL94_MENU_AUTO")) {
                accepted = true;
                done = true;
            }
        }
        if (std::getenv("NHL94_MENU_AUTO") && step == 0 && league_shot) {
            step = 1;
            cursor = club;
        }
        SDL_Delay(16);
    }

    if (pad) {
        SDL_GameControllerClose(pad);
    }
    cache.clear();
    SDL_DestroyRenderer(renderer);
    SDL_DestroyWindow(window);
    return accepted;
}

void load_state(nhl94_world::MainMenuState& state) {
    char home_league[16];
    char home[8];
    char away_league[16];
    char away[8];
    char rating[16];
    nhl94_world_picker_current(home_league, sizeof(home_league), home, sizeof(home), away_league,
                               sizeof(away_league), away, sizeof(away), rating, sizeof(rating));
    state.match.home_league = home_league;
    state.match.home = home;
    state.match.away_league = away_league;
    state.match.away = away;
    state.match.rating_mode = rating;
    nhl94_world_menu_options(&state.match.play_mode, &state.match.players, &state.match.period_length,
                             &state.match.goalies, &state.match.user_records, &state.match.penalties,
                             &state.match.line_changes);
    state.match.classic_quirks = nhl94_world_classic_quirks();
}

bool store_state(const nhl94_world::MainMenuState& state) {
    char err[256];
    if (!nhl94_world_apply_picked_match(state.match.home_league.c_str(), state.match.home.c_str(),
                                        state.match.away_league.c_str(), state.match.away.c_str(),
                                        state.match.rating_mode.c_str(), err, (int)sizeof(err))) {
        std::fprintf(stderr, "world edition: %s\n", err);
        return false;
    }
    nhl94_world_apply_menu_options(state.match.play_mode, state.match.players,
                                   state.match.period_length, state.match.goalies,
                                   state.match.user_records, state.match.penalties,
                                   state.match.line_changes);
    nhl94_world_set_classic_quirks(state.match.classic_quirks);
    return true;
}

}  // namespace

extern "C" int nhl94_world_run_season(int continue_existing);
extern "C" int nhl94_world_season_save_exists(void);

extern "C" void nhl94_world_set_game_windows_visible(int visible) {
    for (Uint32 id = 1; id <= 8; ++id) {
        SDL_Window* window = SDL_GetWindowFromID(id);
        if (!window) {
            continue;
        }
        if (visible) {
            SDL_ShowWindow(window);
        } else {
            SDL_HideWindow(window);
        }
    }
}

extern "C" int nhl94_world_run_main_menu(void) {
#ifdef _WIN32
    SetConsoleOutputCP(CP_UTF8);
    SetConsoleCP(CP_UTF8);
#endif
    char err[512];
    if (!nhl94_world_prepare_picker(err, (int)sizeof(err))) {
        std::fprintf(stderr, "world edition: menu could not load clubs: %s\n", err);
        return 0;
    }

    nhl94_world::MainMenuState state;
    load_state(state);
    // The menu logic works on the league directory. Reload it in this process
    // through the same files the picker already opened.
    nhl94_world::WorldDatabase db;
    {
        bool mode_ok = false;
        const nhl94_world::RatingScaleMode mode =
            nhl94_world::rating_mode_from_name(state.match.rating_mode, mode_ok);
        const nhl94_world::LoadResult loaded =
            nhl94_world::load_league_directory(nhl94_world_selection_data_dir(), mode);
        if (!loaded.ok) {
            std::fprintf(stderr, "world edition: %s\n", loaded.error.c_str());
            return 0;
        }
        db = loaded.db;
    }

    SDL_Window* window = nullptr;
    SDL_Renderer* renderer = nullptr;
    if (!open_window("NHL '94 World Edition", window, renderer)) {
        return 0;
    }
    SDL_GameController* pad = open_pad();
    LogoCache cache;
    cache.renderer = renderer;

    bool done = false;
    bool started = false;
    bool menu_shot = false;
    bool team_shot = false;
    int auto_step = 0;

    while (!done) {
        SDL_Event event;
        while (SDL_PollEvent(&event)) {
            if (event.type == SDL_QUIT) {
                done = true;
            }
            const Nav nav = nav_from_event(event);
            std::string error;
            if (nav == Nav::Up) {
                nhl94_world::menu_move_row(state, -1);
            } else if (nav == Nav::Down) {
                nhl94_world::menu_move_row(state, 1);
            } else if (nav == Nav::Left) {
                nhl94_world::menu_adjust(state, db, -1, error);
            } else if (nav == Nav::Right) {
                nhl94_world::menu_adjust(state, db, 1, error);
            } else if (nav == Nav::Back) {
                done = true;
            } else if (nav == Nav::Accept) {
                if (state.row == static_cast<int>(nhl94_world::MenuRow::StartGame)) {
                    if (state.match.play_mode == nhl94_world::kPlayModeSeason) {
                        cache.clear();
                        SDL_DestroyRenderer(renderer);
                        SDL_DestroyWindow(window);
                        renderer = nullptr;
                        window = nullptr;
                        if (pad) {
                            SDL_GameControllerClose(pad);
                            pad = nullptr;
                        }
                        // An existing save continues. A new season starts only when none is saved.
                        if (nhl94_world_run_season(nhl94_world_season_save_exists()) != 0) {
                            started = true;
                            done = true;
                        } else if (!open_window("NHL '94 World Edition", window, renderer)) {
                            return 0;
                        } else {
                            cache.renderer = renderer;
                            pad = open_pad();
                        }
                    } else {
                        started = store_state(state);
                        done = true;
                    }
                } else if (nhl94_world::menu_row_is_team(state.row)) {
                    const bool home = state.row == static_cast<int>(nhl94_world::MenuRow::Team1);
                    std::string league = home ? state.match.home_league : state.match.away_league;
                    std::string abbrev = home ? state.match.home : state.match.away;
                    cache.clear();
                    SDL_DestroyRenderer(renderer);
                    SDL_DestroyWindow(window);
                    renderer = nullptr;
                    window = nullptr;
                    if (run_team_menu(home, league, abbrev)) {
                        nhl94_world::menu_choose_club(state, db, home, league, abbrev, error);
                    }
                    if (!open_window("NHL '94 World Edition", window, renderer)) {
                        return 0;
                    }
                    cache.renderer = renderer;
                }
            }
        }

        fill_rect(renderer, 0, 0, kWidth, kHeight, 8, 18, 32);
        fill_rect(renderer, 16, 12, kWidth - 32, 148, 28, 36, 48);
        SDL_SetRenderDrawColor(renderer, 236, 236, 236, 255);
        nhl94_world_draw_text(renderer, 28, 18, "NHL 94 WORLD EDITION", 2);

        const int away_league = find_league_index(state.match.away_league.c_str());
        const int away_club = find_club_index(away_league, state.match.away.c_str());
        const int home_league = find_league_index(state.match.home_league.c_str());
        const int home_club = find_club_index(home_league, state.match.home.c_str());

        // 1994 setup places Team 2, the visitor, on the left and Team 1, home, on the right.
        // Each logo sits in its own slot so the city and club name stay beside it.
        const int banner_logo = 72;
        const int away_logo_x = 32;
        const int home_logo_x = kWidth - 32 - banner_logo;
        const int away_text_x = away_logo_x + banner_logo + 14;
        const int home_text_right = home_logo_x - 14;
        draw_logo_slot(renderer, cache, away_league, away_club, away_logo_x, 48, banner_logo);
        draw_logo_slot(renderer, cache, home_league, home_club, home_logo_x, 48, banner_logo);
        SDL_SetRenderDrawColor(renderer, 210, 216, 224, 255);
        nhl94_world_draw_text(renderer, away_text_x, 52, "TEAM 2  AWAY", 2);
        draw_text_right(renderer, home_text_right, 52, "TEAM 1  HOME", 2);
        SDL_SetRenderDrawColor(renderer, 255, 255, 255, 255);
        nhl94_world_draw_text(renderer, away_text_x, 76,
                              nhl94_world_picker_club_city(away_league, away_club), 2);
        nhl94_world_draw_text(renderer, away_text_x, 98,
                              nhl94_world_picker_club_name(away_league, away_club), 2);
        draw_text_right(renderer, home_text_right, 76,
                        nhl94_world_picker_club_city(home_league, home_club), 2);
        draw_text_right(renderer, home_text_right, 98,
                        nhl94_world_picker_club_name(home_league, home_club), 2);
        SDL_SetRenderDrawColor(renderer, 180, 196, 160, 255);
        nhl94_world_draw_text(renderer, away_text_x, 122, nhl94_world_picker_league_short(away_league),
                              2);
        draw_text_right(renderer, home_text_right, 122, nhl94_world_picker_league_short(home_league),
                        2);

        fill_rect(renderer, 40, 176, kWidth - 80, 400, 46, 52, 62);
        for (int row = 0; row < nhl94_world::menu_row_count(); ++row) {
            const int y = 180 + row * 32;
            const bool team = nhl94_world::menu_row_is_team(row);
            if (row == state.row) {
                fill_rect(renderer, 52, y - 4, kWidth - 104, 30, team ? 92 : 28, team ? 64 : 78,
                          team ? 28 : 120);
            }
            if (team) {
                SDL_SetRenderDrawColor(renderer, 255, 214, 96, 255);
            } else if (row == state.row) {
                SDL_SetRenderDrawColor(renderer, 255, 255, 255, 255);
            } else {
                SDL_SetRenderDrawColor(renderer, 214, 220, 228, 255);
            }
            nhl94_world_draw_text(renderer, 68, y, nhl94_world::menu_row_label(row), 2);
            if (row == static_cast<int>(nhl94_world::MenuRow::StartGame)) {
                continue;
            }
            std::string value;
            if (team) {
                const bool home = row == static_cast<int>(nhl94_world::MenuRow::Team1);
                value = nhl94_world::menu_team_text(state, db, home);
                draw_arrow(renderer, 430, y + 2, false);
                draw_arrow(renderer, kWidth - 78, y + 2, true);
                nhl94_world_draw_text(renderer, 448, y, value.c_str(), 2);
            } else {
                value = nhl94_world::menu_option_text(state, row);
                nhl94_world_draw_text(renderer, 360, y, value.c_str(), 2);
            }
        }

        const bool gamepad = pad != nullptr;
        std::string hint = nhl94_world::menu_hint(state, gamepad);
        SDL_SetRenderDrawColor(renderer, 236, 220, 160, 255);
        if (nhl94_world::menu_row_is_team(state.row)) {
            draw_arrow(renderer, 28, 596, false);
            draw_arrow(renderer, 42, 596, true);
            const char* rest = gamepad ? "Change team   A: Team Menu"
                                       : "Change team   Enter: Team Menu";
            nhl94_world_draw_text(renderer, 60, 592, rest, 2);
        } else {
            nhl94_world_draw_text(renderer, 28, 592, hint.c_str(), 2);
        }
        SDL_RenderPresent(renderer);

        if (!menu_shot) {
            const char* shot = std::getenv("NHL94_MENU_SHOT");
            if (shot && shot[0]) {
                nhl94_world_write_ppm(shot, renderer, kWidth, kHeight);
            }
            menu_shot = true;
        }
        if (std::getenv("NHL94_MENU_AUTO")) {
            if (auto_step == 0 && menu_shot) {
                state.row = static_cast<int>(nhl94_world::MenuRow::Team1);
                auto_step = 1;
            } else if (auto_step == 1 && !team_shot) {
                const char* shot = std::getenv("NHL94_MENU_TEAM_SHOT");
                if (shot && shot[0]) {
                    nhl94_world_write_ppm(shot, renderer, kWidth, kHeight);
                }
                team_shot = true;
                auto_step = 2;
            } else if (auto_step == 2) {
                std::string league = state.match.home_league;
                std::string abbrev = state.match.home;
                cache.clear();
                SDL_DestroyRenderer(renderer);
                SDL_DestroyWindow(window);
                renderer = nullptr;
                window = nullptr;
                std::string error;
                if (run_team_menu(true, league, abbrev)) {
                    nhl94_world::menu_choose_club(state, db, true, league, abbrev, error);
                }
                if (!open_window("NHL '94 World Edition", window, renderer)) {
                    return 0;
                }
                cache.renderer = renderer;
                auto_step = 3;
            } else if (auto_step == 3) {
                started = store_state(state);
                done = true;
            }
        }
        SDL_Delay(16);
    }

    if (pad) {
        SDL_GameControllerClose(pad);
    }
    cache.clear();
    if (renderer) {
        SDL_DestroyRenderer(renderer);
    }
    if (window) {
        SDL_DestroyWindow(window);
    }
    if (!started) {
        std::fprintf(stderr, "world edition: main menu closed without starting a game\n");
        return 0;
    }
    std::fprintf(stderr, "world edition: menu selected %s %s vs %s %s (%s)\n",
                 state.match.home_league.c_str(), state.match.home.c_str(),
                 state.match.away_league.c_str(), state.match.away.c_str(),
                 state.match.rating_mode.c_str());
    return 1;
}
