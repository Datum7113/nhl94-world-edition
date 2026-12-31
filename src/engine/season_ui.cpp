// Season setup and hub. Player count is chosen before each user game,
// not locked when the season is created.

#include "nhl94_world/main_menu.hpp"
#include "nhl94_world/match_setup.hpp"
#include "nhl94_world/nhl94_world_bridge.h"
#include "nhl94_world/season.hpp"
#include "nhl94_world/world_db.hpp"

#include <SDL.h>

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <string>
#include <vector>

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#else
#include <unistd.h>
#endif

extern "C" void nhl94_world_draw_text(void* renderer, int x, int y, const char* text, int scale);

namespace {

constexpr int kWidth = 1040;
constexpr int kHeight = 640;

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

bool open_window(SDL_Window*& window, SDL_Renderer*& renderer) {
    if (SDL_InitSubSystem(SDL_INIT_VIDEO | SDL_INIT_EVENTS | SDL_INIT_GAMECONTROLLER) != 0) {
        return false;
    }
    window = SDL_CreateWindow("NHL '94 World Edition - Season", SDL_WINDOWPOS_CENTERED,
                              SDL_WINDOWPOS_CENTERED, kWidth, kHeight, SDL_WINDOW_SHOWN);
    if (!window) {
        return false;
    }
    renderer = SDL_CreateRenderer(window, -1, SDL_RENDERER_ACCELERATED);
    if (!renderer) {
        renderer = SDL_CreateRenderer(window, -1, SDL_RENDERER_SOFTWARE);
    }
    return renderer != nullptr;
}

void close_window(SDL_Window*& window, SDL_Renderer*& renderer) {
    if (renderer) {
        SDL_DestroyRenderer(renderer);
        renderer = nullptr;
    }
    if (window) {
        SDL_DestroyWindow(window);
        window = nullptr;
    }
}

void fill(SDL_Renderer* renderer, int x, int y, int w, int h, Uint8 r, Uint8 g, Uint8 b) {
    SDL_SetRenderDrawColor(renderer, r, g, b, 255);
    SDL_Rect rect{x, y, w, h};
    SDL_RenderFillRect(renderer, &rect);
}

bool file_exists(const std::string& path) {
    FILE* file = std::fopen(path.c_str(), "rb");
    if (!file) {
        return false;
    }
    std::fclose(file);
    return true;
}

// season.json sits next to the executable, beside world_edition.ini.
std::string save_path() {
    char dir[1024];
    dir[0] = '\0';
#ifdef _WIN32
    char path[1024];
    const DWORD n = GetModuleFileNameA(nullptr, path, sizeof(path));
    if (n > 0 && n < sizeof(path)) {
        char* slash = std::strrchr(path, '\\');
        char* fwd = std::strrchr(path, '/');
        if (fwd && (!slash || fwd > slash)) {
            slash = fwd;
        }
        if (slash) {
            slash[1] = '\0';
            std::strncpy(dir, path, sizeof(dir) - 1);
            dir[sizeof(dir) - 1] = '\0';
        }
    }
#else
    char path[1024];
    const ssize_t n = readlink("/proc/self/exe", path, sizeof(path) - 1);
    if (n > 0) {
        path[n] = '\0';
        char* slash = std::strrchr(path, '/');
        if (slash) {
            slash[1] = '\0';
            std::strncpy(dir, path, sizeof(dir) - 1);
            dir[sizeof(dir) - 1] = '\0';
        }
    }
#endif
    const std::string beside_exe = dir[0] ? std::string(dir) + "season.json" : std::string();
    if (!beside_exe.empty() && file_exists(beside_exe)) {
        return beside_exe;
    }
    if (file_exists("season.json")) {
        return "season.json";
    }
    return beside_exe.empty() ? "season.json" : beside_exe;
}

const char* choice_label(const std::string& choice) {
    if (choice == "2p") {
        return "2 Players";
    }
    if (choice == "sim") {
        return "Sim";
    }
    return "1 Player";
}

std::string cycle_choice(const std::string& choice, int delta) {
    const char* values[] = {"1p", "2p", "sim"};
    int index = 0;
    for (int i = 0; i < 3; ++i) {
        if (choice == values[i]) {
            index = i;
        }
    }
    index = (index + delta) % 3;
    if (index < 0) {
        index += 3;
    }
    return values[index];
}

bool load_db(nhl94_world::WorldDatabase& db) {
    char rating[16] = "world";
    nhl94_world_picker_current(nullptr, 0, nullptr, 0, nullptr, 0, nullptr, 0, rating, sizeof(rating));
    bool ok = false;
    const nhl94_world::RatingScaleMode mode = nhl94_world::rating_mode_from_name(rating, ok);
    const nhl94_world::LoadResult loaded =
        nhl94_world::load_league_directory(nhl94_world_selection_data_dir(), mode);
    if (!loaded.ok) {
        std::fprintf(stderr, "world edition: %s\n", loaded.error.c_str());
        return false;
    }
    db = loaded.db;
    return true;
}

// Returns false if the user backs out.
bool run_setup(const nhl94_world::WorldDatabase& db, std::string& league_id, std::string& team) {
    SDL_Window* window = nullptr;
    SDL_Renderer* renderer = nullptr;
    if (!open_window(window, renderer)) {
        return false;
    }
    int league = 0;
    int club = 0;
    int row = 0;  // 0 league, 1 team, 2 start
    bool accepted = false;
    bool done = false;
    while (!done) {
        SDL_Event event;
        while (SDL_PollEvent(&event)) {
            if (event.type == SDL_QUIT) {
                done = true;
            }
            const Nav nav = nav_from_event(event);
            const int leagues = nhl94_world_picker_league_count();
            if (nav == Nav::Up) {
                row = (row + 2) % 3;
            } else if (nav == Nav::Down) {
                row = (row + 1) % 3;
            } else if (nav == Nav::Left || nav == Nav::Right) {
                const int delta = nav == Nav::Right ? 1 : -1;
                if (row == 0 && leagues > 0) {
                    league = (league + delta) % leagues;
                    if (league < 0) {
                        league += leagues;
                    }
                    club = 0;
                } else if (row == 1) {
                    const int clubs = nhl94_world_picker_club_count(league);
                    if (clubs > 0) {
                        club = (club + delta) % clubs;
                        if (club < 0) {
                            club += clubs;
                        }
                    }
                }
            } else if (nav == Nav::Back) {
                done = true;
            } else if (nav == Nav::Accept && row == 2) {
                accepted = true;
                done = true;
            }
        }
        fill(renderer, 0, 0, kWidth, kHeight, 8, 18, 32);
        SDL_SetRenderDrawColor(renderer, 255, 255, 255, 255);
        nhl94_world_draw_text(renderer, 40, 28, "SEASON SETUP", 3);
        const char* rows[] = {"League", "Team", "Start season"};
        for (int i = 0; i < 3; ++i) {
            const int y = 120 + i * 48;
            if (i == row) {
                fill(renderer, 36, y - 8, kWidth - 72, 40, 28, 78, 120);
            }
            SDL_SetRenderDrawColor(renderer, 255, 255, 255, 255);
            nhl94_world_draw_text(renderer, 56, y, rows[i], 2);
            if (i == 0) {
                nhl94_world_draw_text(renderer, 280, y, nhl94_world_picker_league_name(league), 2);
            } else if (i == 1) {
                nhl94_world_draw_text(renderer, 280, y, nhl94_world_picker_club_label(league, club), 2);
            }
        }
        SDL_SetRenderDrawColor(renderer, 236, 220, 160, 255);
        nhl94_world_draw_text(renderer, 40, 580, "Left/Right change   Enter select   Esc back", 2);
        SDL_RenderPresent(renderer);
        SDL_Delay(16);
    }
    close_window(window, renderer);
    if (!accepted) {
        return false;
    }
    league_id = nhl94_world_picker_league_id(league);
    team = nhl94_world_picker_club_abbrev(league, club);
    (void)db;
    return true;
}

enum class HubRow { Next, Choice, SimToUser, Standings, Schedule, Bracket, Count };

// 1 = start a played game, 0 = leave the hub.
int run_hub(const nhl94_world::WorldDatabase& db, nhl94_world::SeasonState& state) {
    SDL_Window* window = nullptr;
    SDL_Renderer* renderer = nullptr;
    if (!open_window(window, renderer)) {
        return 0;
    }
    int row = 0;
    int page = 0;  // 0 hub, 1 standings, 2 schedule, 3 bracket
    std::string choice = state.last_choice.empty() ? "1p" : state.last_choice;
    std::string message;
    bool done = false;
    int result = 0;
    while (!done) {
        SDL_Event event;
        while (SDL_PollEvent(&event)) {
            if (event.type == SDL_QUIT) {
                done = true;
            }
            const Nav nav = nav_from_event(event);
            if (page != 0) {
                if (nav == Nav::Back || nav == Nav::Accept) {
                    page = 0;
                }
                continue;
            }
            const int rows = static_cast<int>(HubRow::Count);
            if (nav == Nav::Up) {
                row = (row + rows - 1) % rows;
            } else if (nav == Nav::Down) {
                row = (row + 1) % rows;
            } else if (nav == Nav::Back) {
                done = true;
            } else if ((nav == Nav::Left || nav == Nav::Right) && row == static_cast<int>(HubRow::Choice)) {
                choice = cycle_choice(choice, nav == Nav::Right ? 1 : -1);
            } else if (nav == Nav::Accept) {
                std::string error;
                const int index = nhl94_world::season_next_game(state);
                if (row == static_cast<int>(HubRow::Standings)) {
                    page = 1;
                } else if (row == static_cast<int>(HubRow::Schedule)) {
                    page = 2;
                } else if (row == static_cast<int>(HubRow::Bracket)) {
                    page = 3;
                } else if (row == static_cast<int>(HubRow::SimToUser)) {
                    if (!nhl94_world::season_sim_to_user_game(db, state, save_path(), error)) {
                        message = error;
                    } else {
                        message = "Saved. Stopped at the next game for " +
                                  nhl94_world::season_player_team(state) + ".";
                    }
                } else if (index < 0) {
                    message = state.champion.empty() ? "Season complete."
                                                     : state.champion + " wins the " + state.trophy + ".";
                } else if (row == static_cast<int>(HubRow::Choice) || row == static_cast<int>(HubRow::Next)) {
                    const nhl94_world::SeasonGame& game = state.games[static_cast<std::size_t>(index)];
                    const bool user = nhl94_world::season_user_in_game(state, index);
                    if (!user || choice == "sim") {
                        if (!nhl94_world::season_sim_game(db, state, game.id, save_path(), error)) {
                            message = error;
                        } else {
                            const nhl94_world::SeasonGame& done_game =
                                state.games[static_cast<std::size_t>(index)];
                            message = nhl94_world::season_score_text(done_game);
                            choice = state.last_choice;
                        }
                    } else if (!nhl94_world::season_begin_played_game(state, game.id, choice, save_path(),
                                                                      error)) {
                        message = error;
                    } else {
                        const bool home = game.home == nhl94_world::season_player_team(state);
                        const char* home_abbrev = game.home.c_str();
                        const char* away_abbrev = game.away.c_str();
                        char err[256];
                        nhl94_world_apply_picked_match(state.league_id.c_str(), home_abbrev,
                                                       state.league_id.c_str(), away_abbrev, "world", err,
                                                       (int)sizeof(err));
                        int period = 1, goalies = 0, records = 1, penalties = 0, lines = 1, players = 1,
                            play_mode = 0;
                        nhl94_world_menu_options(&play_mode, &players, &period, &goalies, &records,
                                                 &penalties, &lines);
                        if (choice == "2p") {
                            players = 3;  // Two - Teammates
                        } else {
                            players = home ? 1 : 2;  // One - Home or One - Visitor
                        }
                        nhl94_world_apply_menu_options(nhl94_world::kPlayModeExhibition, players, period,
                                                       goalies, records, penalties, lines);
                        result = 1;
                        done = true;
                    }
                }
            }
        }

        fill(renderer, 0, 0, kWidth, kHeight, 8, 18, 32);
        SDL_SetRenderDrawColor(renderer, 255, 255, 255, 255);
        std::string title =
            state.league_id + "  " + nhl94_world::season_player_team(state) + "  " + state.phase;
        nhl94_world_draw_text(renderer, 36, 24, title.c_str(), 2);
        if (page == 1) {
            const auto rows = nhl94_world::season_standings(db, state);
            for (std::size_t i = 0; i < rows.size() && i < 22; ++i) {
                char line[96];
                std::snprintf(line, sizeof(line), "%2d  %s  GP %d  PTS %d  GF %d  GA %d",
                              static_cast<int>(i + 1), rows[i].abbrev.c_str(), rows[i].gp, rows[i].pts,
                              rows[i].gf, rows[i].ga);
                nhl94_world_draw_text(renderer, 48, 64 + static_cast<int>(i) * 24, line, 2);
            }
        } else if (page == 2) {
            int shown = 0;
            const int next = nhl94_world::season_next_game(state);
            const int start = next > 8 ? next - 8 : 0;
            for (int i = start; i < static_cast<int>(state.games.size()) && shown < 22; ++i) {
                const nhl94_world::SeasonGame& game = state.games[static_cast<std::size_t>(i)];
                const std::string line = nhl94_world::season_score_text(game) +
                                         (game.done ? "  " + game.decided_by : "");
                nhl94_world_draw_text(renderer, 48, 64 + shown * 24, line.c_str(), 2);
                ++shown;
            }
        } else if (page == 3) {
            int shown = 0;
            for (const nhl94_world::SeasonSeries& series : state.series) {
                char line[128];
                std::snprintf(line, sizeof(line), "%s  %s %d - %d %s%s", series.round.c_str(),
                              series.high.c_str(), series.wins_high, series.wins_low, series.low.c_str(),
                              series.done ? "  done" : "");
                nhl94_world_draw_text(renderer, 48, 64 + shown * 24, line, 2);
                ++shown;
            }
            if (state.series.empty()) {
                nhl94_world_draw_text(renderer, 48, 80, "The playoff bracket opens after the regular season.",
                                      2);
            }
        } else {
            const int index = nhl94_world::season_next_game(state);
            std::string next = "Season complete";
            if (index >= 0) {
                next = nhl94_world::season_score_text(state.games[static_cast<std::size_t>(index)]);
            } else if (!state.champion.empty()) {
                next = state.champion + " wins the " + state.trophy;
            }
            const char* labels[] = {"Next game", "This game", "Sim to next user game", "Standings",
                                    "Schedule", "Playoff bracket"};
            for (int i = 0; i < static_cast<int>(HubRow::Count); ++i) {
                const int y = 90 + i * 42;
                if (i == row) {
                    fill(renderer, 32, y - 6, kWidth - 64, 36, 28, 78, 120);
                }
                SDL_SetRenderDrawColor(renderer, 255, 255, 255, 255);
                nhl94_world_draw_text(renderer, 48, y, labels[i], 2);
                if (i == 0) {
                    nhl94_world_draw_text(renderer, 420, y, next.c_str(), 2);
                } else if (i == 1) {
                    nhl94_world_draw_text(renderer, 420, y, choice_label(choice), 2);
                }
            }
            if (!message.empty()) {
                SDL_SetRenderDrawColor(renderer, 236, 220, 160, 255);
                nhl94_world_draw_text(renderer, 48, 520, message.c_str(), 2);
            }
        }
        SDL_SetRenderDrawColor(renderer, 236, 220, 160, 255);
        nhl94_world_draw_text(renderer, 36, 590,
                              "Left/Right choose 1 Player, 2 Players, or Sim   Esc back", 2);
        SDL_RenderPresent(renderer);
        SDL_Delay(16);
    }
    close_window(window, renderer);
    return result;
}

}  // namespace

extern "C" const char* nhl94_world_season_save_path(void) {
    static std::string path;
    path = save_path();
    return path.c_str();
}

extern "C" int nhl94_world_season_save_exists(void) {
    return file_exists(save_path()) ? 1 : 0;
}

// continue_existing: open the saved season. Otherwise run setup and create one.
// Returns 1 when the hub chose to play the next user game.
extern "C" int nhl94_world_run_season(int continue_existing) {
    char err[512];
    if (!nhl94_world_prepare_picker(err, (int)sizeof(err))) {
        std::fprintf(stderr, "world edition: %s\n", err);
        return 0;
    }
    nhl94_world::WorldDatabase db;
    if (!load_db(db)) {
        return 0;
    }
    nhl94_world::SeasonState state;
    std::string error;
    if (continue_existing && file_exists(save_path())) {
        if (!nhl94_world::season_load(save_path(), db, state, error)) {
            std::fprintf(stderr, "world edition: %s\n", error.c_str());
            return 0;
        }
    } else {
        std::string league;
        std::string team;
        if (!run_setup(db, league, team)) {
            return 0;
        }
        const std::uint64_t seed = static_cast<std::uint64_t>(std::time(nullptr)) & 0x1FFFFFFFFFFFFFULL;
        if (!nhl94_world::season_create(db, league, team, seed, state, error) ||
            !nhl94_world::season_save(save_path(), state, error)) {
            std::fprintf(stderr, "world edition: %s\n", error.c_str());
            return 0;
        }
    }
    return run_hub(db, state);
}
