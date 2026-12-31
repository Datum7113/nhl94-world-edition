#include "test_harness.hpp"

#include "nhl94_world/match_setup.hpp"
#include "nhl94_world/nhl94_world_bridge.h"
#include "nhl94_world/nhl94_rom.hpp"
#include "nhl94_world/rom_crc.hpp"
#include "nhl94_world/world_db.hpp"

#include <cstdint>
#include <cstdlib>
#include <fstream>
#include <string>
#include <vector>

#ifndef NHL94_WORLD_LEAGUE_DIR
#define NHL94_WORLD_LEAGUE_DIR "data/leagues"
#endif

namespace {

bool range_changed_only_in(const std::vector<std::uint8_t>& before,
                           const std::vector<std::uint8_t>& after, std::uint32_t home_addr,
                           std::uint32_t away_addr, std::uint32_t home_size,
                           std::uint32_t away_size) {
    if (before.size() != after.size()) {
        return false;
    }
    for (std::size_t i = 0; i < before.size(); ++i) {
        if (before[i] == after[i]) {
            continue;
        }
        const bool in_home = i >= home_addr && i < home_addr + home_size;
        const bool in_away = i >= away_addr && i < away_addr + away_size;
        const bool in_home_ptr = i >= nhl94_world::kTeam0Pointer &&
                                 i < nhl94_world::kTeam0Pointer + 4u;
        const bool in_away_ptr = i >= nhl94_world::kTeam0Pointer + 4u &&
                                 i < nhl94_world::kTeam0Pointer + 8u;
        const bool in_checksum = i == 0x18Eu || i == 0x18Fu;
        const bool in_game_checksum_pad = i >= nhl94_world::kNhl94ChecksumPadOffset &&
                                          i < nhl94_world::kNhl94ChecksumPadOffset + 4u;
        const bool in_team_select_defaults = i >= nhl94_world::kMenuTeam1DefaultRom &&
                                             i < nhl94_world::kMenuTeam2DefaultRom + 2u;
        if (!in_home && !in_away && !in_home_ptr && !in_away_ptr && !in_checksum &&
            !in_game_checksum_pad && !in_team_select_defaults) {
            std::fprintf(stderr, "unexpected ROM change at $%06zX\n", i);
            return false;
        }
    }
    return true;
}

void check_cross_league(nhl94_world::RatingScaleMode mode, const char* mode_name,
                        std::uint32_t scratch_offset, bool expect_full_roster) {
    using namespace nhl94_world;
    MatchSelection selection;
    selection.data_dir = NHL94_WORLD_LEAGUE_DIR;
    selection.rating_mode = mode_name;
    selection.scratch_offset = scratch_offset;

    std::vector<std::uint8_t> rom = make_synthetic_rom();
    const std::vector<std::uint8_t> before = rom;
    const std::uint32_t checksum_before = nhl94_game_checksum(rom.data(), rom.size());
    const MatchSetupResult setup = inject_selected_match(rom.data(), rom.size(), selection);
    if (!setup.ok) {
        std::fprintf(stderr, "SKA vs TOR setup failed (%s): %s\n", mode_name, setup.error.c_str());
    }
    CHECK(setup.ok);
    CHECK_EQ(setup.home_id, std::string("ska"));
    CHECK_EQ(setup.away_id, std::string("tor"));

    std::string error;
    DecodedTeam home;
    DecodedTeam away;
    CHECK(decode_team_block(rom.data(), rom.size(), setup.home_block_addr, home, error));
    CHECK(decode_team_block(rom.data(), rom.size(), setup.away_block_addr, away, error));
    CHECK_EQ(home.abbrev, std::string("SKA"));
    CHECK_EQ(away.abbrev, std::string("TOR"));
    CHECK_EQ(home.city, std::string("Saint Petersburg"));
    CHECK_EQ(away.city, std::string("Toronto"));
    CHECK(home.players.size() >= 6u);
    CHECK(away.players.size() >= 6u);
    CHECK(home.players.size() <= static_cast<std::size_t>(kNhl94MaxRoster));
    CHECK(away.players.size() <= static_cast<std::size_t>(kNhl94MaxRoster));
    CHECK_EQ(static_cast<int>(home.players.size()), setup.home_players);
    CHECK_EQ(static_cast<int>(away.players.size()), setup.away_players);
    if (expect_full_roster) {
        CHECK_EQ(home.players.size(), static_cast<std::size_t>(kNhl94MaxRoster));
        CHECK_EQ(away.players.size(), static_cast<std::size_t>(kNhl94MaxRoster));
        CHECK_EQ(setup.home_block_addr, scratch_offset);
    } else {
        CHECK(setup.home_block_addr >= kVerifiedFfTailOffset);
        CHECK(setup.away_block_addr + setup.away_block_size <=
              kVerifiedFfTailOffset + kVerifiedFfTailSize);
        CHECK(setup.home_block_size + setup.away_block_size <= kVerifiedFfTailSize);
    }

    const std::uint8_t ceiling = mode == RatingScaleMode::LeagueRelative ? 6 : 5;
    for (const Player& player : home.players) {
        CHECK(player.ratings.offensive_awareness <= ceiling);
        CHECK(player.ratings.speed <= ceiling);
    }
    for (const Player& player : away.players) {
        CHECK(player.ratings.offensive_awareness <= 6);
        CHECK(player.ratings.speed <= 6);
    }

    CHECK_EQ(read_team_pointer(rom.data(), 0), setup.home_block_addr);
    CHECK_EQ(read_team_pointer(rom.data(), 1), setup.away_block_addr);
    CHECK_EQ(rom_header_checksum(rom.data(), rom.size()),
             static_cast<std::uint16_t>((rom[0x18E] << 8) | rom[0x18F]));
    CHECK_EQ(nhl94_game_checksum(rom.data(), rom.size()), checksum_before);
    CHECK(range_changed_only_in(before, rom, setup.home_block_addr, setup.away_block_addr,
                                setup.home_block_size, setup.away_block_size));
}

}  // namespace

void test_match_setup() {
    using namespace nhl94_world;

    MatchSelection parsed;
    CHECK(apply_match_arg(parsed, "--home-league", "khl"));
    CHECK(apply_match_arg(parsed, "--home", "ska"));
    CHECK(apply_match_arg(parsed, "--away-league", "nhl"));
    CHECK(apply_match_arg(parsed, "--away", "tor"));
    CHECK(apply_match_arg(parsed, "--rating-mode", "arcade"));
    CHECK(apply_match_arg(parsed, "--data-dir", NHL94_WORLD_LEAGUE_DIR));
    CHECK_EQ(parsed.home, std::string("ska"));
    CHECK_EQ(parsed.rating_mode, std::string("arcade"));
    CHECK(!apply_match_arg(parsed, "--not-a-world-flag", "x"));
    CHECK(parsed.enabled);
    CHECK(apply_match_arg(parsed, "--world-off", ""));
    CHECK(!parsed.enabled);
    CHECK(apply_match_arg(parsed, "--world-edition", "on"));
    CHECK(parsed.enabled);
    CHECK(apply_match_arg(parsed, "--world-edition", "off"));
    CHECK(!parsed.enabled);
    CHECK(!apply_match_arg(parsed, "--world-edition", "maybe"));

    const char* ini_path = "world_edition_test.ini";
    {
        std::ofstream out(ini_path);
        out << "# cross-league exhibition\n";
        out << "home_league=khl\n";
        out << "home=SKA\n";
        out << "away_league=nhl\n";
        out << "away=TOR\n";
        out << "rating_mode=world\n";
        out << "data_dir=" << NHL94_WORLD_LEAGUE_DIR << "\n";
        out << "world_edition=off\n";
    }
    MatchSelection from_ini;
    std::string ini_error;
    CHECK(load_match_ini(ini_path, from_ini, ini_error));
    CHECK_EQ(from_ini.home, std::string("SKA"));
    CHECK_EQ(from_ini.away_league, std::string("nhl"));
    CHECK(!from_ini.enabled);
    std::remove(ini_path);

    // Full 26-man blocks need the synthetic scratch region used by the other
    // injection tests. Auto placement on the same image uses the FF tail and
    // keeps the largest roster that fits.
    check_cross_league(RatingScaleMode::WorldAbsolute, "world", 0x00080000u, true);
    check_cross_league(RatingScaleMode::LeagueRelative, "arcade", 0x00080000u, true);
    check_cross_league(RatingScaleMode::WorldAbsolute, "world", 0, false);
    check_cross_league(RatingScaleMode::LeagueRelative, "arcade", 0, false);

    MatchSelection bad;
    bad.data_dir = NHL94_WORLD_LEAGUE_DIR;
    bad.home = "ZZZ";
    std::vector<std::uint8_t> rom = make_synthetic_rom();
    const MatchSetupResult missing = inject_selected_match(rom.data(), rom.size(), bad);
    CHECK(!missing.ok);
    CHECK(missing.error.find("ZZZ") != std::string::npos);
    CHECK(missing.error.find("SKA") != std::string::npos);
    CHECK(missing.error.find("TOR") != std::string::npos);

    MatchSelection khl_tor;
    khl_tor.data_dir = NHL94_WORLD_LEAGUE_DIR;
    khl_tor.home_league = "khl";
    khl_tor.home = "TOR";
    khl_tor.away_league = "nhl";
    khl_tor.away = "TOR";
    const MatchSetupResult torpedo = inject_selected_match(rom.data(), rom.size(), khl_tor);
    if (!torpedo.ok) {
        std::fprintf(stderr, "KHL TOR vs NHL TOR failed: %s\n", torpedo.error.c_str());
    }
    CHECK(torpedo.ok);
    CHECK_EQ(torpedo.home_id, std::string("torpedo"));
    CHECK_EQ(torpedo.away_id, std::string("tor"));

    const char* rom_path = std::getenv("NHL94_ROM_PATH");
    if (rom_path && rom_path[0]) {
        std::ifstream in(rom_path, std::ios::binary);
        CHECK(static_cast<bool>(in));
        std::vector<std::uint8_t> real((std::istreambuf_iterator<char>(in)),
                                       std::istreambuf_iterator<char>());
        CHECK_EQ(real.size(), static_cast<std::size_t>(kNhl94RomSize));
        CHECK_EQ(crc32_ieee(real.data(), real.size()), kNhl94RomCrc32);
        CHECK_EQ(nhl94_game_checksum(real.data(), real.size()), kNhl94GameChecksum);
        CHECK_EQ(real[kNhl94ChecksumPadOffset], static_cast<std::uint8_t>(0xFF));
        CHECK_EQ(real[kNhl94ChecksumPadOffset + 1], static_cast<std::uint8_t>(0xFF));
        CHECK_EQ(real[kNhl94ChecksumPadOffset + 2], static_cast<std::uint8_t>(0xFF));
        CHECK_EQ(real[kNhl94ChecksumPadOffset + 3], static_cast<std::uint8_t>(0xFF));
        const std::vector<std::uint8_t> original = real;

        // A 1 MB copy still cannot hold two full 26-man Core 7 blocks.
        std::vector<std::uint8_t> cartridge = real;
        MatchSelection live;
        live.data_dir = NHL94_WORLD_LEAGUE_DIR;
        const MatchSetupResult shrunk = inject_selected_match(cartridge.data(), cartridge.size(), live);
        CHECK(shrunk.ok);
        CHECK(shrunk.home_players < kNhl94MaxRoster || shrunk.away_players < kNhl94MaxRoster);

        // The runtime map is 4 MB. Full match rosters go at $100000, and the
        // 1 MB cartridge image changes only at the slot pointers and checksums.
        real.resize(kExpandedRomSize, 0);
        const MatchSetupResult injected = inject_selected_match(real.data(), real.size(), live);
        if (!injected.ok) {
            std::fprintf(stderr, "real ROM inject failed: %s\n", injected.error.c_str());
        }
        CHECK(injected.ok);
        CHECK_EQ(injected.home_players, kNhl94MaxRoster);
        CHECK_EQ(injected.away_players, kNhl94MaxRoster);
        CHECK_EQ(injected.home_block_addr, kExpandedRomBase);
        CHECK_EQ(injected.away_block_addr, kExpandedRomBase + injected.home_block_size);
        DecodedTeam home;
        DecodedTeam away;
        std::string error;
        CHECK(decode_team_block(real.data(), real.size(), injected.home_block_addr, home, error));
        CHECK(decode_team_block(real.data(), real.size(), injected.away_block_addr, away, error));
        CHECK_EQ(home.abbrev, std::string("SKA"));
        CHECK_EQ(away.abbrev, std::string("TOR"));
        CHECK_EQ(home.players.size(), static_cast<std::size_t>(kNhl94MaxRoster));
        CHECK_EQ(away.players.size(), static_cast<std::size_t>(kNhl94MaxRoster));
        CHECK_EQ(nhl94_game_checksum(real.data(), real.size()), kNhl94GameChecksum);
        CHECK_EQ(real[kMenuTeam1DefaultRom], static_cast<std::uint8_t>(0));
        CHECK_EQ(real[kMenuTeam1DefaultRom + 1], static_cast<std::uint8_t>(live.home_slot));
        CHECK_EQ(real[kMenuTeam2DefaultRom], static_cast<std::uint8_t>(0));
        CHECK_EQ(real[kMenuTeam2DefaultRom + 1], static_cast<std::uint8_t>(live.away_slot));
        std::vector<std::uint8_t> cartridge_after(real.begin(), real.begin() + kNhl94RomSize);
        CHECK(range_changed_only_in(original, cartridge_after, injected.home_block_addr,
                                    injected.away_block_addr, injected.home_block_size,
                                    injected.away_block_size));
        CHECK(real[0x0E0000] == original[0x0E0000]);
        CHECK_EQ(rom_header_checksum(real.data(), real.size()),
                 static_cast<std::uint16_t>((real[0x18E] << 8) | real[0x18F]));
        std::ifstream again(rom_path, std::ios::binary);
        std::vector<std::uint8_t> disk((std::istreambuf_iterator<char>(again)),
                                      std::istreambuf_iterator<char>());
        CHECK(disk == original);
    }

    CHECK(nhl94_world_apply_selection_arg("--home-league", "khl"));
    CHECK(nhl94_world_apply_selection_arg("--home", "SKA"));
    CHECK(nhl94_world_apply_selection_arg("--away-league", "nhl"));
    CHECK(nhl94_world_apply_selection_arg("--away", "TOR"));
    CHECK(nhl94_world_apply_selection_arg("--rating-mode", "arcade"));
    CHECK(nhl94_world_apply_selection_arg("--data-dir", NHL94_WORLD_LEAGUE_DIR));
    CHECK(!nhl94_world_apply_selection_arg("--not-a-world-flag", "x"));
    CHECK(nhl94_world_selection_enabled());
    CHECK(nhl94_world_apply_selection_arg("--world-off", ""));
    CHECK(!nhl94_world_selection_enabled());
    CHECK(nhl94_world_apply_selection_arg("--world-edition", "on"));
    CHECK(nhl94_world_selection_enabled());
    std::vector<std::uint8_t> bridge_rom = make_synthetic_rom();
    char bridge_err[256];
    std::uint32_t bridge_home = 0;
    std::uint32_t bridge_away = 0;
    int bridge_home_players = 0;
    int bridge_away_players = 0;
    CHECK(nhl94_world_inject_selected(bridge_rom.data(), bridge_rom.size(), &bridge_home,
                                      &bridge_away, &bridge_home_players, &bridge_away_players,
                                      bridge_err, (int)sizeof(bridge_err)));
    DecodedTeam bridge_decoded;
    std::string bridge_decode_error;
    CHECK(decode_team_block(bridge_rom.data(), bridge_rom.size(), bridge_home, bridge_decoded,
                            bridge_decode_error));
    CHECK_EQ(bridge_decoded.abbrev, std::string("SKA"));
    CHECK(bridge_home_players >= 6);
    CHECK(bridge_away_players >= 6);
    CHECK(std::string(nhl94_world_selection_summary()).find("SKA") != std::string::npos);

    // Pants are independent of the opposite jersey. SKA uses the dark accent,
    // Toronto uses blue. Both lines of a club share that pants colour.
    const std::uint16_t ska_pants = rgb888_to_genesis_cram(Rgb888{0, 51, 141});
    const std::uint16_t tor_pants = rgb888_to_genesis_cram(Rgb888{0, 32, 91});
    const std::uint16_t ska_home = rgb888_to_genesis_cram(Rgb888{200, 16, 46});
    const std::uint16_t tor_away = rgb888_to_genesis_cram(Rgb888{255, 255, 255});
    CHECK_EQ(bridge_decoded.home_palette[3], ska_pants);
    CHECK_EQ(bridge_decoded.away_palette[3], ska_pants);
    CHECK_EQ(bridge_decoded.home_palette[11], ska_home);
    CHECK_EQ(bridge_decoded.away_palette[11], tor_away);
    CHECK_EQ(bridge_decoded.home_palette[10], ska_pants);
    CHECK_EQ(bridge_decoded.home_palette[0], kCramIce);
    CHECK_EQ(bridge_decoded.home_palette[6], kCramSkin);
    CHECK_EQ(bridge_decoded.home_palette[14], kCramShared14);
    DecodedTeam bridge_away_decoded;
    CHECK(decode_team_block(bridge_rom.data(), bridge_rom.size(), bridge_away, bridge_away_decoded,
                            bridge_decode_error));
    CHECK_EQ(bridge_away_decoded.abbrev, std::string("TOR"));
    CHECK_EQ(bridge_away_decoded.home_palette[3], tor_pants);
    CHECK_EQ(bridge_away_decoded.away_palette[3], tor_pants);
    CHECK_EQ(bridge_away_decoded.away_palette[11], tor_away);
    CHECK_EQ(bridge_away_decoded.home_palette[11],
             rgb888_to_genesis_cram(Rgb888{0, 32, 91}));
}
