#include "test_harness.hpp"

#include "nhl94_world/club_logo.hpp"
#include "nhl94_world/main_menu.hpp"
#include "nhl94_world/match_setup.hpp"
#include "nhl94_world/world_db.hpp"

#include <cstdio>
#include <string>

#ifndef NHL94_WORLD_LEAGUE_DIR
#define NHL94_WORLD_LEAGUE_DIR "data/leagues"
#endif

void test_main_menu() {
    const nhl94_world::LoadResult loaded =
        nhl94_world::load_league_directory(NHL94_WORLD_LEAGUE_DIR,
                                           nhl94_world::RatingScaleMode::WorldAbsolute);
    CHECK(loaded.ok);
    if (!loaded.ok) {
        std::fprintf(stderr, "league directory: %s\n", loaded.error.c_str());
        return;
    }

    nhl94_world::MainMenuState state;
    CHECK_EQ(state.row, static_cast<int>(nhl94_world::MenuRow::PlayMode));
    CHECK_EQ(std::string(nhl94_world::menu_option_text(state, state.row)), std::string("Exhibition"));
    std::string error;
    CHECK(nhl94_world::menu_adjust(state, loaded.db, 1, error));
    CHECK_EQ(state.match.play_mode, nhl94_world::kPlayModeSeason);
    CHECK_EQ(std::string(nhl94_world::menu_option_text(state, state.row)), std::string("Season"));
    CHECK(nhl94_world::menu_adjust(state, loaded.db, 1, error));
    CHECK_EQ(state.match.play_mode, nhl94_world::kPlayModeNewPlayoffs);
    CHECK_EQ(state.match.players, 7);
    CHECK(nhl94_world::menu_adjust(state, loaded.db, 1, error));
    CHECK_EQ(state.match.play_mode, nhl94_world::kPlayModeNewPlayoffs7);
    CHECK(nhl94_world::menu_adjust(state, loaded.db, 1, error));
    CHECK_EQ(state.match.play_mode, nhl94_world::kPlayModeShootout);
    CHECK(nhl94_world::menu_adjust(state, loaded.db, 1, error));
    CHECK_EQ(state.match.play_mode, nhl94_world::kPlayModeExhibition);
    // Shootout accepts Demo, and Demo stays legal when Play Mode returns to Exhibition.
    CHECK_EQ(state.match.players, 0);

    nhl94_world::menu_move_row(state, 1);
    CHECK_EQ(state.row, static_cast<int>(nhl94_world::MenuRow::Players));
    CHECK(nhl94_world::menu_adjust(state, loaded.db, 1, error));
    CHECK_EQ(state.match.players, 1);
    CHECK(nhl94_world::menu_adjust(state, loaded.db, 1, error));
    CHECK_EQ(state.match.players, 2);
    CHECK_EQ(std::string(nhl94_world::menu_players_name(state.match.play_mode, state.match.players)),
             std::string("One - Visitor"));

    nhl94_world::menu_move_row(state, -1);
    CHECK_EQ(state.row, static_cast<int>(nhl94_world::MenuRow::PlayMode));
    nhl94_world::menu_move_row(state, -1);
    CHECK_EQ(state.row, static_cast<int>(nhl94_world::MenuRow::StartGame));

    state.row = static_cast<int>(nhl94_world::MenuRow::PeriodLength);
    CHECK(nhl94_world::menu_adjust(state, loaded.db, 1, error));
    CHECK_EQ(state.match.period_length, 2);
    CHECK(nhl94_world::menu_adjust(state, loaded.db, 1, error));
    CHECK_EQ(state.match.period_length, 0);

    // Team rows step inside the current league and wrap. The league stays put.
    state.row = static_cast<int>(nhl94_world::MenuRow::Team1);
    state.match.home_league = "khl";
    state.match.home = "SKA";
    CHECK(nhl94_world::menu_adjust(state, loaded.db, 1, error));
    CHECK_EQ(state.match.home_league, std::string("khl"));
    CHECK_EQ(state.match.home, std::string("SCH"));
    CHECK(nhl94_world::menu_adjust(state, loaded.db, -1, error));
    CHECK_EQ(state.match.home, std::string("SKA"));
    const nhl94_world::League* khl = loaded.db.find_league("khl");
    CHECK(khl != nullptr);
    if (khl) {
        state.match.home = khl->teams.back().abbrev;
        CHECK(nhl94_world::menu_adjust(state, loaded.db, 1, error));
        CHECK_EQ(state.match.home_league, std::string("khl"));
        CHECK_EQ(state.match.home, khl->teams.front().abbrev);
        state.match.home = khl->teams.front().abbrev;
        CHECK(nhl94_world::menu_adjust(state, loaded.db, -1, error));
        CHECK_EQ(state.match.home, khl->teams.back().abbrev);
    }

    // Team Menu can change the league. Later Left/Right stays in that league.
    CHECK(nhl94_world::menu_choose_club(state, loaded.db, true, "nhl", "TOR", error));
    CHECK_EQ(state.match.home_league, std::string("nhl"));
    CHECK_EQ(state.match.home, std::string("TOR"));
    CHECK(nhl94_world::menu_adjust(state, loaded.db, 1, error));
    CHECK_EQ(state.match.home_league, std::string("nhl"));
    CHECK_EQ(state.match.home, std::string("UTA"));
    CHECK(nhl94_world::menu_choose_club(state, loaded.db, true, "khl", "SKA", error));
    const std::string team_text = nhl94_world::menu_team_text(state, loaded.db, true);
    CHECK(team_text.find("KHL") != std::string::npos);
    CHECK(team_text.find("SKA Saint Petersburg") != std::string::npos);

    state.row = static_cast<int>(nhl94_world::MenuRow::Team1);
    const std::string team_hint = nhl94_world::menu_hint(state, false);
    CHECK(team_hint.find("Enter: Team Menu") != std::string::npos);
    CHECK(team_hint.find("Change team") != std::string::npos);
    const std::string pad_hint = nhl94_world::menu_hint(state, true);
    CHECK(pad_hint.find("A: Team Menu") != std::string::npos);
    state.row = static_cast<int>(nhl94_world::MenuRow::PlayMode);
    CHECK(nhl94_world::menu_hint(state, false).find("Change option") != std::string::npos);

    state.match.home = "SKA";
    state.match.away = "TOR";
    state.match.period_length = 0;
    state.match.rating_mode = "arcade";
    const char* ini_path = "world_edition_menu_test.ini";
    CHECK(nhl94_world::save_match_ini(ini_path, state.match, error));
    nhl94_world::MatchSelection loaded_ini;
    CHECK(nhl94_world::load_match_ini(ini_path, loaded_ini, error));
    CHECK_EQ(loaded_ini.home, std::string("SKA"));
    CHECK_EQ(loaded_ini.away, std::string("TOR"));
    CHECK_EQ(loaded_ini.home_league, std::string("khl"));
    CHECK_EQ(loaded_ini.period_length, 0);
    CHECK_EQ(loaded_ini.rating_mode, std::string("arcade"));
    CHECK_EQ(loaded_ini.play_mode, nhl94_world::kPlayModeExhibition);
    CHECK_EQ(loaded_ini.classic_quirks, 0);
    std::remove(ini_path);

    state.row = static_cast<int>(nhl94_world::MenuRow::ClassicQuirks);
    CHECK_EQ(std::string(nhl94_world::menu_row_label(state.row)), std::string("Classic Quirks"));
    CHECK_EQ(std::string(nhl94_world::menu_option_text(state, state.row)), std::string("Off"));
    CHECK(nhl94_world::menu_adjust(state, loaded.db, 1, error));
    CHECK_EQ(state.match.classic_quirks, 1);
    CHECK_EQ(std::string(nhl94_world::menu_option_text(state, state.row)), std::string("On"));
    CHECK(nhl94_world::save_match_ini(ini_path, state.match, error));
    CHECK(nhl94_world::load_match_ini(ini_path, loaded_ini, error));
    CHECK_EQ(loaded_ini.classic_quirks, 1);
    std::remove(ini_path);
    CHECK(nhl94_world::menu_adjust(state, loaded.db, 1, error));
    CHECK_EQ(state.match.classic_quirks, 0);

    nhl94_world::MatchSelection quirks_cli;
    CHECK(nhl94_world::apply_match_arg(quirks_cli, "--classic-quirks", "on"));
    CHECK_EQ(quirks_cli.classic_quirks, 1);
    CHECK(nhl94_world::apply_match_arg(quirks_cli, "classic_quirks", "off"));
    CHECK_EQ(quirks_cli.classic_quirks, 0);

    nhl94_world::MatchSelection cli;
    CHECK(nhl94_world::apply_match_arg(cli, "--period-length", "5"));
    CHECK_EQ(cli.period_length, 0);
    CHECK(nhl94_world::apply_match_arg(cli, "--play-mode", "shootout"));
    CHECK_EQ(cli.play_mode, nhl94_world::kPlayModeShootout);

    const nhl94_world::Team* ska = nhl94_world::find_league_team(loaded.db, "khl", "SKA");
    CHECK(ska != nullptr);
    if (ska) {
        const nhl94_world::ClubBadge badge = nhl94_world::club_badge(*ska);
        CHECK_EQ(badge.abbrev, std::string("SKA"));
        CHECK_EQ(badge.fill.r, ska->home_color.r);
        CHECK_EQ(badge.fill.g, ska->home_color.g);
        CHECK_EQ(badge.fill.b, ska->home_color.b);
        const nhl94_world::Rgb888 border =
            ska->has_accent_color ? ska->accent_color : ska->away_color;
        CHECK_EQ(badge.border.r, border.r);
        CHECK_EQ(badge.border.g, border.g);
        CHECK_EQ(badge.border.b, border.b);
    }
    CHECK_EQ(nhl94_world::club_logo_path("data/leagues", "khl", "ska"),
             std::string("data/logos/khl/SKA.png"));
    nhl94_world::ClubLogoImage missing;
    std::string logo_error;
    CHECK(!nhl94_world::load_club_logo_png("data/logos/khl/SKA.png", missing, logo_error));

    const unsigned char png[] = {
        0x89, 0x50, 0x4E, 0x47, 0x0D, 0x0A, 0x1A, 0x0A, 0x00, 0x00, 0x00, 0x0D, 0x49, 0x48, 0x44,
        0x52, 0x00, 0x00, 0x00, 0x02, 0x00, 0x00, 0x00, 0x02, 0x08, 0x06, 0x00, 0x00, 0x00, 0x72,
        0xB6, 0x0D, 0x24, 0x00, 0x00, 0x00, 0x19, 0x49, 0x44, 0x41, 0x54, 0x78, 0xDA, 0x63, 0x38,
        0x21, 0xA0, 0xF7, 0x9F, 0x41, 0x21, 0xFA, 0x3F, 0xC3, 0x7F, 0x20, 0x60, 0x30, 0xEE, 0xFD,
        0x0F, 0x00, 0x4A, 0xF5, 0x09, 0x3B, 0x06, 0x78, 0xCC, 0x9D, 0x00, 0x00, 0x00, 0x00, 0x49,
        0x45, 0x4E, 0x44, 0xAE, 0x42, 0x60, 0x82};
    const char* png_path = "club_logo_test.png";
    {
        std::FILE* file = std::fopen(png_path, "wb");
        CHECK(file != nullptr);
        if (file) {
            CHECK_EQ(std::fwrite(png, 1, sizeof(png), file), sizeof(png));
            std::fclose(file);
        }
    }
    nhl94_world::ClubLogoImage image;
    CHECK(nhl94_world::load_club_logo_png(png_path, image, logo_error));
    CHECK_EQ(image.width, 2);
    CHECK_EQ(image.height, 2);
    if (image.rgba.size() == 16) {
        CHECK_EQ(image.rgba[0], static_cast<std::uint8_t>(200));
        CHECK_EQ(image.rgba[1], static_cast<std::uint8_t>(16));
        CHECK_EQ(image.rgba[2], static_cast<std::uint8_t>(46));
        CHECK_EQ(image.rgba[4], static_cast<std::uint8_t>(0));
        CHECK_EQ(image.rgba[5], static_cast<std::uint8_t>(32));
        CHECK_EQ(image.rgba[6], static_cast<std::uint8_t>(91));
    }
    std::remove(png_path);
}
