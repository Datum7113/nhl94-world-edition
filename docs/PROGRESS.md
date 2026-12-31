# Progress

**NHL '94 World Edition** is a non-commercial fan project: world pro hockey
on top of Sega Genesis *NHL Hockey '94*, using NHL94Recomp as the on-ice
match engine.

ROM dumps are never stored in this repository. The user supplies a legal
USA/EU 1 MB `NHL94.bin` (CRC32 `9438F5DD`) locally.

## Architecture

Hybrid layout:

1. **NHL94Recomp** statically recompiles the user's dump to native C on
   Windows (VS 2022 + CMake + SDL2). `game/nhl94_spec.c` owns the `GameSpec`
   hooks. The runner keeps the cartridge image in `g_rom`, a 4 MB map
   (`$000000`..`$3FFFFF`) that the 68K bus reads with no 1 MB mirror, and
   WRAM in `g_ram` (`$FF0000`, 64 KB).
2. **This repository** owns the world-league database, rating mapper, and
   ROM/WRAM team-injection layer in C++17 / C11. The match engine stays
   replaceable; later phases (schedules, injuries, affiliates, Dynasty,
   league rules, rink sizes) live here rather than in ROM hacks.

The core library and unit tests build on Linux and Windows **without**
`NHL94.bin`. `-DNHL94_WORLD_EDITION=ON` plus `-DNHL94_ROM_PATH=...` fetches
NHL94Recomp at commit `8bab2505b2de77c140ceacdab887eddeb31468c8` into the
build tree and builds the hooked match engine. See `docs/WINDOWS_BUILD.md`.

## Commits

| Commit | Summary |
|---|---|
| `446b7b0` | CMake core library, Genesis CRAM conversion (`0000BBB0GGG0RRR0`), CRC32 identity helpers, tests that run without a ROM. |
| `35e040c` | World-league JSON model (`League` / `Team` / `Player`), sample 2025-2026 fixture (NHL + SHL, two teams each), loader/validator, deterministic stat-to-rating stub. |
| `0676e98` | NHL '94 team-block encoder/decoder, nibble/BCD packing, synthetic 1 MB injection, C bridge `nhl94_world_bridge.h`, `nhl94_spec` adapter example, round-trip tests. |
| `dba2806` | `docs/PROGRESS.md` and `docs/MAINTAINER_REVIEW.md` with architecture, Windows build steps, and dump-verification checklist. |
| `6b504c3` | Record the documentation commit hash in PROGRESS.md. |
| `f3557de` | Rename README and CMake metadata to NHL '94 World Edition. |
| `051d810` | Verify ROM offsets on CRC32 `9438F5DD` and fix team-block packing, palette lines, lineups, and goalie-count words. |
| `afa618e` | Promotion/relegation helpers with stable team IDs and league pyramid metadata. |
| `1ad499e` | Record the promotion commit hash in PROGRESS.md. |
| `0acd65e` | Calibrated Core 7 world-scale rating mapper with CTest coverage. |
| `2669314` | Verified 2025-2026 NHL importer, full 32-team JSON, match-lineup packing, and integration tests. |
| `778ebdf` | Document Core 7 rating ranges and 2025-2026 NHL import notes. |
| `afb7a88` | Record the documentation commit hash in PROGRESS.md. |
| `bf80f42` | Full 0-6 rating range and Arcade `LeagueRelative` mode. |
| `8bc1e5f` | Verified 2025-2026 SHL importer, 14-team JSON, and dual-mode CTest. |
| `f50ed22` | Document full 0-6 ratings, Arcade mode, and the 2025-2026 SHL import. |
| `f8a5f52` | Record the documentation commit hash in PROGRESS.md. |
| `fe6382b` | Backfill unverified handedness with Right-handed (`R`) and track those players in `docs/UNVERIFIED_PLAYERS.md`. |
| `7388029` | Record the handedness-fallback commit hash in PROGRESS.md. |
| `f4be3b7` | Verified 2025-2026 National League importer, 14-team JSON, and dual-mode CTest. |
| `e813c1e` | Record the National League import commit hash in PROGRESS.md. |
| `1e7a562` | Apply the maintainer's handedness checks and switch the fallback to Left. |
| `ff77c29` | Verified 2025-2026 Liiga importer, 16-team JSON, and dual-mode CTest. |
| `dc9a2e1` | Apply the maintainer's National League and Liiga roster verifications. |
| `3b56abd` | Verified 2025-2026 DEL importer, 14-team JSON, and dual-mode CTest. |
| `d409c79` | Clear the DEL unverified-player checklist after the maintainer review. |
| `9fda900` | Verified 2025-2026 Czech Extraliga importer, 14-team JSON, and dual-mode CTest. |
| `1c7996e` | Verified 2025-2026 KHL importer, 22-team JSON, and dual-mode CTest for all 126 Core 7 clubs. |
| `411a4f1` | Core 7 match selection, cross-league injection, and Genesis header checksum refresh. |
| `cd0bb67` | Restore NHL '94's boot longword checksum after match injection. |
| `234c3c6` | `--world-off` / `world_edition=off`, and a real-ROM boot check that rejects the solid-red screen. |
| `1e82895` | Record the checksum and world-off commits in PROGRESS.md. |
| `94e980e` | Place full 26-man match rosters in the 4 MB runtime ROM map. |
| `c773de7` | Map uniform pants separately from the opposite jersey colour. |
| `84bc064` | Add a pre-game picker for any of the 126 Core 7 clubs. |
| `389c30b` | Draw UTF-8 club names in the pre-game picker, and set the Windows console to UTF-8. |
| `18826e5` | Record the roster branch merge and picker UTF-8 fix in PROGRESS.md. |
| `1a955d0` | Record the documentation commit hash in PROGRESS.md. |
| `9236417` | Open the 1994 team screen on the picked home and away clubs. |
| `947b5c4` | Record the team-select preselection in PROGRESS.md. |
| `b97b59e` | Record the documentation commit hash in PROGRESS.md. |
| `9f7cb77` | Add the World Edition main menu and generated club badges. |
| `18bf8d2` | Record the main-menu commit hash in PROGRESS.md. |
| `45e76b2` | Fix two-player playoff continuation and the verified 1994 gameplay bugs behind Classic Quirks. |
| `ac428a8` | Record the bug-fix commit hash in PROGRESS.md. |
| `e2284e9` | Hide the 1994 center-ice logo and pre-game slot banners. |
| `8366c4b` | Record the slot-art commit hash in PROGRESS.md. |
| `ad9a451` | Draw the World Edition pre-game banners in black and white. |
| `f422991` | Record the banner commit hash in PROGRESS.md. |
| `94dc1df` | Remove personal names and machine paths from the project files. |
| `28c2b5f` | Add the public README, credits, and Windows build steps. |
| `127ceef` | Add season schedules, simulation, standings, playoffs, and atomic saves. |
| `961a76a` | Add the Season hub, per-game 1 Player / 2 Players / Sim choice, and per-club control settings. |

## Core 7 rating calibration

NHL '94 attributes use the full 0..6 range. Weaker skills and depth players
can rate 0 or 1. `RatingScaleMode` is runtime-selectable:

- `WorldAbsolute` — Exhibition / Regular Season / Dynasty. Real league
  ceilings apply.
- `LeagueRelative` (Arcade) — every league normalizes to ceiling 6 from the
  same roster/stats JSON.

| League | WorldAbsolute | LeagueRelative |
|---|---|---|
| NHL | 0..6 | 0..6 |
| KHL / SHL / National League | 0..5 | 0..6 |
| Liiga / Czech Extraliga / DEL | 0..4 | 0..6 |

Mapper: `src/core/rating_map.cpp`. C bridge:
`nhl94_world_set_rating_scale_mode`. Explicit JSON ratings still win.

Example 2025-2026 ratings from the imported JSON files:

| Player | Club | Mode | Key ratings |
|---|---|---|---|
| Connor McDavid | EDM #97 | both | OA 6, SA 6, PA 6, SK 6, DA 5 |
| Auston Matthews | TOR #34 | both | OA 4, SA 5, PA 3, SK 5, DA 4 |
| Steven Lorentz | TOR #18 | both | OA 1, SA 1, PA 1, SK 3, DA 4 |
| Scott Wedgewood | COL G #41 | both | agility 6, DA 6, puck control 6 |
| Joseph Woll | TOR G #60 | both | agility 1, DA 1, puck control 2 |
| Oscar Lindberg | SKE #24 | WorldAbsolute | OA 5, SA 5, PA 5, SK 5, DA 4 |
| Oscar Lindberg | SKE #24 | Arcade | OA 6, SA 6, PA 6, SK 6, DA 5 |
| Jonathan Dahlén | TIK #54 | WorldAbsolute | OA 5, SA 5, PA 4, SK 5, DA 4 |
| Jonathan Dahlén | TIK #54 | Arcade | OA 6, SA 6, PA 5, SK 6, DA 5 |
| Tobias Normann | FHC G #30 | WorldAbsolute | agility 5, DA 5, puck control 5 |
| Tobias Normann | FHC G #30 | Arcade | agility 6, DA 6, puck control 6 |
| Gustav Hillström | BIF | WorldAbsolute | 27 GP, 1 point, OA 0, PA 0 |
| Markus Granlund | GSC #60 | WorldAbsolute | OA 5, SA 4, PA 5, SK 5, DA 4 |
| Markus Granlund | GSC #60 | Arcade | OA 6, SA 5, PA 6, SK 6, DA 5 |
| Matej Stransky | HCD #44 | WorldAbsolute | OA 5, SA 5, PA 4, SK 5, DA 5 |
| Matej Stransky | HCD #44 | Arcade | OA 6, SA 6, PA 5, SK 6, DA 6 |
| Simon Hrubec | ZSC G #30 | WorldAbsolute | agility 4, DA 5, puck control 5 |
| Simon Hrubec | ZSC G #30 | Arcade | agility 5, DA 6, puck control 6 |
| Marlon Graf | SCR #69 | WorldAbsolute | 52 GP, 5 points, OA 0, SA 1 |
| Janis Embacher | SCR #13 | WorldAbsolute | 20 GP, 0 points, OA 0, PA 0 |
| Benjamin Rautiainen | TAP #78 | WorldAbsolute | OA 4, SA 4, PA 4, SK 4, DA 4 |
| Benjamin Rautiainen | TAP #78 | Arcade | OA 6, SA 6, PA 6, SK 6, DA 6 |
| Mikael Ruohomaa | LUK #93 | WorldAbsolute | OA 4, SA 3, PA 4, SK 4, DA 2 |
| Mikael Ruohomaa | LUK #93 | Arcade | OA 6, SA 4, PA 6, SK 6, DA 4 |
| Christian Heljanko | TAP G #30 | WorldAbsolute | agility 3, DA 3, puck control 3 |
| Christian Heljanko | TAP G #30 | Arcade | agility 5, DA 5, puck control 5 |
| Juuso Pulli | JYP #2 | WorldAbsolute | 52 GP, 2 points, OA 0, PA 0 |

NHL ratings are identical in both modes because the NHL ceiling is already 6.

## Current capabilities

- Load and validate the sample world JSON, the full 2025-2026 NHL file
  (32 teams, 1146 players), the full 2025-2026 SHL file (14 teams,
  470 players), the full 2025-2026 National League file (14 teams,
  502 players), the full 2025-2026 Liiga file (16 teams, 601 players),
  the full 2025-2026 DEL file (14 teams, 415 players), the full
  2025-2026 Czech Extraliga file (14 teams, 481 players), and the full
  2025-2026 KHL file (22 teams, 872 players). All 7 Core leagues and
  126 teams are imported.
- Pack goalie catching hand into NHL '94 attribute byte 4: `L` (catches
  Left / regular) is `00`, `R` (catches Right / full right) is `01`. Byte 5
  stays `00`.
- Convert RGB888 team colours to Genesis CRAM words.
- Pack jersey numbers as BCD and ratings as 4-bit nibble pairs.
- Encode a team into the dump-verified NHL '94 block layout and inject two
  selected teams into a synthetic 1 MB buffer, then decode them back.
- Select a match-ready NHL '94 lineup (up to 4 goalies, 26 unique-jersey
  players) from a full season roster, folding UTF-8 names to ASCII at encode
  time.
- Call the same path from C, matching how `nhl94_spec.c` will hook in.
- Parse all 28 original teams from the local dump in a one-off local check
  (ROM never committed) and round-trip sample clubs through injection.
- Keep team IDs stable across divisions. `League` carries `pyramid_id`,
  `tier`, `promotes_to`, and `relegates_to`. `move_team` / `swap_teams`
  change membership without touching colours or rosters.
- Re-run `python3 tools/import_nhl_2025_26.py`,
  `python3 tools/import_shl_2025_26.py`,
  `python3 tools/import_nl_2025_26.py`,
  `python3 tools/import_liiga_2025_26.py`,
  `python3 tools/import_del_2025_26.py`,
  `python3 tools/import_extraliga_2025_26.py`, or
  `python3 tools/import_khl_2025_26.py` to refresh those JSON files.
  The NL and DEL importers need the EliteProspects 2025-26 roster tables
  when those pages cannot be fetched automatically. CTest stays offline and
  ROM-free.
- Keep a player whose handedness cannot be verified automatically, using
  Left (`L`) as the fallback for both skaters and goalies, and track that
  player in `docs/UNVERIFIED_PLAYERS.md`. Missing 2025-26 jerseys still
  omit the player until a number is verified. NHL, SHL, National League,
  Liiga, DEL, Czech Extraliga, and KHL checklists are currently clear.
- Switch rating scale at runtime with `set_rating_scale_mode` /
  `nhl94_world_set_rating_scale_mode`.

## Match selection

The selection parser accepts `world_edition.ini` and the flags
`--home-league`, `--home`, `--away-league`, `--away`, `--rating-mode`,
`--data-dir`, and `--world-off` to choose any two of the 126 Core 7 clubs
or to boot the unmodified cartridge. `world_edition=off` in the ini file
does the same; `--world-off` wins over the file. Defaults are KHL
SKA at home and NHL Toronto away, WorldAbsolute ratings, NHL '94 slots 0
and 1. `TOR` is resolved inside the named league, so KHL Torpedo and NHL
Toronto stay distinct. An unknown abbreviation prints the valid
abbreviations for that league.

`inject_selected_match` loads the seven league JSON files, injects the two
clubs, restores NHL '94's boot longword sum (`Calc_Checksum` at `$0FFAC0`,
expected `$8AB9F121`) with a compensation word at `$01AD98`, and refreshes
the Genesis header checksum at `$00018E`. The Genesis header word is not
the red-screen check. On the verified dump, full 26-man Core 7 blocks do
not fit the original slots or the 1264-byte `$0FFB10` tail. A 1 MB buffer
still keeps the largest roster that fits those regions. The recompiled
runner passes the 4 MB `g_rom` map, and auto placement then writes the
full blocks at `$100000`. Those bytes sit outside the cartridge image, so
the boot longword sum changes only because the slot pointers at `$00030E`
change, and the existing `$01AD98` compensation still restores
`$8AB9F121`. The Genesis header sum covers the 1 MB image only.

A local copy of CRC32 `9438F5DD` injected SKA and Toronto with 26 players
each at `$100000` and `$100364`. The team-select screen read those blocks:
Anaheim showed Saint Petersburg and Boston showed Toronto, and the team
records held pointers `$100000` and `$100364`. The file on disk stayed
CRC32 `9438F5DD`. CTest covers both rating modes on the synthetic 1 MB
image, including a full 26-man inject at scratch `$080000`, and skips the
real-dump check when `NHL94_ROM_PATH` is unset.

## Uniform colours

The home team wears the club `home_color` line and the away team wears
the `away_color` line. Pants use `pants_color`, defaulting to
`home_color`, on both lines. Toronto's pants are blue. SKA's pants are
the dark accent `[0, 51, 141]`. Stripes use `accent_color` when it
differs from the jersey. Socks use the pants colour.

The centre-ice logo is drawn from the home club's same 16-colour line.
Anaheim's 1994 logo uses indices 0, 2, 7, 8, 9, 11, 12, 13, and 14.
Boston's uses 0, 1, 2, 5, 6, 8, 9, 10, 11, 12, 13, and 15. Separating
the logo from the uniform is not available in the team block, so the
1994 logo recolours with the home uniform. Shared ice, skin, stick, and
shadow entries stay unchanged so that logo keeps its contrast. A later
logo phase has to supply art for this line or give the logo its own
CRAM line.

## Club picker

A launch that does not pass both `--home` and `--away` opens an SDL
picker with the seven Core leagues and their clubs. Up and Down move,
Enter selects, and Esc goes back. The chosen clubs replace the ini
defaults. `--no-picker` keeps the ini file. Passing both club flags
skips the picker, which is what the boot check does.

The picker reads league JSON as UTF-8 and draws Latin-1 Supplement and
Latin Extended-A letters, including the Czech, Slovak, German, Swedish,
Finnish, and Swiss names in Core 7. The built-in 5x7 font adds those
marks itself. A code point with no glyph falls back to ASCII (`ö` to
`o`, `š` to `s`) rather than `?`. In-game NHL '94 names stay on the
existing ASCII fold, because the 1994 font cannot show diacritics.
On Windows the hook sets the console output code page to UTF-8 before
it prints.

Windows testing covered `cursor/full-26-man-rosters-3169` on Windows: the picker,
full 26-man rosters, and uniforms worked, including KHL Torpedo vs
Admiral. That branch was fast-forwarded into `main` at `389c30b`.
After the merge, CTest passed `nhl94_world_tests`,
`nhl94_world_linkage_check`, and `nhl94_world_recomp_boot`.
The maintainer confirmed `main` at `1a955d0`: the picker shows the accented
club names.

A normal launch now opens the World Edition main menu and skips the EA
logo, title, and 1994 setup screens. `--classic-menus` restores that
original flow. The menu follows the 1994 setup layout: Team 2, the away
club, is the left banner, and Team 1, the home club, is the right banner.
Each banner shows the city, club name, league, and a logo slot. The rows
are Play Mode, Players, Team 1, Team 2, Rating Mode, and the remaining
1994 setup options. Play Mode labels the stock single-game value
Exhibition. The live values on CRC32 `9438F5DD` are 0 Exhibition,
2 New Playoffs, 3 New Playoffs/7 game, and 4 Shootout. Value 1 is
Continue Playoffs and is not offered on a fresh setup. Left and Right on
a team row step through the clubs in that row's current league. Enter or
A opens the Team Menu, which picks a league and then a club and shows
the highlighted club badge in the top-right corner. Start Game writes
the chosen option words, injects the two clubs, and jumps to the 1994
pre-game screen.

Until real club logos are added, each logo slot is a badge drawn from
the club colours and the three-letter abbreviation. A PNG at
`data/logos/<league>/<ABBR>.png` replaces that badge when the file is
present. The 1994 NHL logos are not used for World Edition clubs.

`--classic-menus` still uses the earlier picker and the 1994 team screen.
`LoadDefMenuOptions` at `$017C72` copies nine menu words from `$017C8E` to `$FFD048`. Team 1
is the home side and Team 2 is the visitor. The stock defaults are
Montreal and Los Angeles, stored at `$017C92` and `$017C94`. Injection
writes the home slot into Team 1 and the away slot into Team 2, then
repairs the boot checksum. On the stock slots that is Anaheim's slot for
home and Boston's slot for away. The right banner is Team 1. The live
indices are `$FFD04C` / `$FFD04E`, and the game copies them to `$FFC330`
(home) and `$FFC332` (visitor). The player can still scroll to the
original 1994 teams. CTest `nhl94_world_recomp_team_select` reaches that
screen on the real dump, checks the WRAM indices, and scrolls both sides.
CTest `nhl94_world_recomp_pregame` starts SKA vs Toronto with a 5-minute
period and checks the pre-game screen. After `9f7cb77`, CTest passed
`nhl94_world_tests` (91120 checks), `nhl94_world_linkage_check`,
`nhl94_world_recomp_boot`, `nhl94_world_recomp_team_select`, and
`nhl94_world_recomp_pregame`.

## Original NHL '94 bugs

The maintainer approved the World Edition menu at `18bf8d2`. Crash and flow fixes
always apply. Gameplay quirks sit behind Classic Quirks: Off is the
fixed default, On restores the 1994 behavior. The choice is a menu row,
`classic_quirks` in `world_edition.ini`, and `--classic-quirks`.

NHL94Recomp bakes the original instructions into generated C, so a write
to `g_rom` does not change those instructions. The fixes are instruction
hooks listed in `game/game.toml`. The matching bytes are also written to
the loaded image, and both the NHL '94 boot sum and the Genesis header
checksum are repaired. No ROM bytes are committed.

Addresses below were checked on CRC32 `9438F5DD`.

| Bug | Status | Evidence |
|---|---|---|
| Two-player Playoffs continue as the other two-player mode | Fixed | Password decode `$0180A6` forces pojoy 1 and 2 to 4 when `$FFD046` is 0. Apply at `$017CCA` subtracts 2 from values >= 2, so head-to-head survives and teammates becomes head-to-head. The hook at `$0180B4` leaves pojoy 1 unchanged and still lets pojoy 2 become 4. Continue Playoffs was not replayed from a password in this run. |
| Crash when several players are penalized or leave the box together | Not reproduced | Valid even penalty types `$12`, `$16`, and `$18` were forced for two and three home players, then those timers were expired together. Play resumed and the list cleared. An odd type such as `$09` indexes `$018E0C` at an odd address and tears the penalty text; that stimulus is not a legal penalty. |
| Player cards, stats, Edit Lines, user records for injected clubs | No crash found | SKA vs Toronto opened Edit Lines, Team Roster, the ratings page, player cards, and user-record name entry. A sweep of all 126 Core 7 clubs opened the roster and ratings page and stayed on the pre-game screen. Three stars were not reached. The 1994 team-select banners still show the slot city names. |
| Weight wrap and C-then-B check | Toggle | `$013D64` doubles 120 to 240 for a person, then byte weight math wraps. The forum NOP of the beq at `$013D6C` makes every checker use 240 and worsens the wrap. Classic Quirks Off starts the double at 60 so the result stays 120. Source: NHL94MatchViewer `GENESIS_MECHANICS.md` section 7.2, and the nhl94.com C-then-B thread. |
| Hot/cold uses one value per player | Toggle | `AttributeCalc` at `$0F7102` clears the rating number, so every rating reads hot/cold byte 0. Off adds the rating at `$0F7110`, so play uses the same per-rating bytes Edit Lines already shows. |
| Missed second assist on a give-and-go | Toggle | `$010188` and `$0F6CE4` copy the first assist onto the second assist. Off keeps the old second assist when the new carrier is already the first assist. |
| Runaway speed | Deferred | Documented as `pfdoff` left set after a boards fall or a taken-over pass reception. The clear sites were not verified to a safe hook in this run. |
| Rocket pass | Deferred | Documented in `passtoa0` at `$00BEAE` as a truncated meeting time. The division site was not verified to a safe hook in this run. |

CTest passed `nhl94_world_tests` (91163 checks), `nhl94_world_linkage_check`,
`nhl94_world_recomp_boot`, `nhl94_world_recomp_team_select`,
`nhl94_world_recomp_pregame`, and `nhl94_world_recomp_bugfix`.

Sources, reimplemented from the documented behavior: NHL94MatchViewer
`docs/GENESIS_MECHANICS.md`; the nhl94.com C-then-B thread; Adam Catalyst
2025 Edition notes for the penalty-box crash and two-player Playoffs;
Chaos81/nhl94-patches, jdc patch notes, and the ROM Bot 4.2 thread as
the community bug list. No code was copied from those sources.

## NHL94Recomp hook

CMake clones NHL94Recomp at `8bab2505b2de77c140ceacdab887eddeb31468c8`
into the build tree, including its pinned `segagenesisrecomp` submodule.
`patches/nhl94_world_edition.patch` is applied to that build-tree copy.
The patch makes `runner/main.c` call `GameSpec.handle_arg` for game flags
and `GameSpec.on_post_reset` immediately after `glue_init`, and it wires
those hooks in `game/nhl94_spec.c` when `NHL94_WORLD_EDITION` is defined.
The hook injects the selected clubs into `g_rom` before the game fiber
runs. Instruction hooks for the original-game fixes are listed in
`game/game.toml` and dispatched from `game/nhl94_spec.c`. Upstream
sources, the ROM, and generated C are not committed.

A Linux build of that hooked runner injected SKA vs Toronto. After the
boot-checksum repair, a headless frame-240 capture matched the unmodified
boot and was not the solid-red checksum screen. `--world-off` skipped
injection and produced the same non-red frame. CTest
`nhl94_world_recomp_boot` runs that check when `NHL94_ROM_PATH` and a
built `NHL94Recomp` are present, and skips otherwise. The maintainer verified
`1e82895` on Windows: SKA vs Toronto booted and played, the team screen
showed the injected cities, and the scoreboard named SKA and TOR.

The C++ hook includes upstream `genesis_runtime.h` inside `extern "C"`.
That header has no C++ guard, and MSVC otherwise looks for a mangled
`g_rom` while `glue.c` defines the C symbol. `nhl94_world_linkage_check`
links the real hook against C definitions of `g_rom` and C references to
the hook entry points. That link is the check that catches this on MSVC.

## Slot art on the rink and pre-game screen

When World Edition clubs are injected and `--classic-menus` is off, the
1994 center-ice logo is replaced with plain ice. The loader at `$0FEA52`
picks that logo by the home slot `$FFC330`, not from the injected team
block. The logo is 24 tiles, and `$FFB020` holds the tile index just
after them. Those tiles sit in a 6x4 block on plane B. The center red
line, faceoff circle, and center dot are other tiles, so they stay.
The logo cells are pointed at the surrounding ice tile and palette, so
the home uniform palette no longer recolors leftover logo pixels.
`nhl94_world_try_draw_center_ice_logo` is the hook for a later
`data/logos/<league>/<ABBR>.png`. It does not draw that file yet.

The pre-game banners are graphics. `ai_LoadTeamBanners` at `$016D18`
builds 22 tiles per club from the slot index, which is why the injected
city strings did not appear there. Those tiles use CRAM line 1. Line 1
index 7 is black, but the line has no white, and indices 5 and 10 are
the 1994 team banner colors. The rewrite fills both banners with black
and draws the city in white, centered. The abbreviation is used when the
city is wider than the banner. The banner cells are pointed at CRAM
line 0, the pre-game UI line, where index 4 is black and index 1 is
white. Lines 2 and 3 are the uniform lines and are left alone.
`nhl94_world_try_draw_pregame_banner` is the hook for later club colors
or logos. The two 8x16 slot logo sprites under the banners are blanked.
Scoreboard abbreviations already come from the injected team block.
`--world-off` and `--classic-menus` leave the 1994 art alone.

CTest `nhl94_world_recomp_rink_art` starts SKA vs Toronto, checks that
each pre-game banner rectangle is only black and white, checks the
faceoff ice, and checks that `--classic-menus` and `--world-off` keep
the original logo tiles. After this change CTest passed
`nhl94_world_tests` (91163 checks), `nhl94_world_linkage_check`,
`nhl94_world_recomp_boot`, `nhl94_world_recomp_team_select`,
`nhl94_world_recomp_pregame`, `nhl94_world_recomp_bugfix`, and
`nhl94_world_recomp_rink_art`.

## Season mode

Play Mode cycles Exhibition, Season, New Playoffs, New Playoffs/7, and
Shootout. Season is World Edition value 100. The cartridge and WRAM still
receive Exhibition 0, because a season match is one 1994 game.

Season setup picks a Core 7 league and one club. It does not lock 1 Player
or 2 Players. The hub then offers the next game, a This game choice of
1 Player, 2 Players, or Sim, sim to the next human game, standings, the
schedule, and the playoff bracket. Left and Right cycle that choice.
The season stores the last confirmed choice in `last_choice` and uses it
as the default for the next human game. A new season starts at `1p`.
Start Game on Season continues `season.json` when that save exists.

The save stores a control setting for every club: `player`, `coach`,
`computer`, or `simulated`. v1 sets the chosen club to Player and every
other club to Computer. Each game stores the resolved control used for
that game: `home_control`, `away_control`, `resolved_control`, and
`active_team`. A played v1 game resolves the Player club against
Computer. A hub simulation of that club's game resolves as Simulated.
A game between two Computer clubs resolves as Computer. An older save
that only names one club is read as that club Player and the others
Computer.

Each finished game records `decided_by`: `1p`, `2p`, `sim`, or
`reload-sim`. A played game is marked in progress and saved before the
match starts. The score is read from `$C6DA` and `$CA3E`, and shots from
`$C6CE` and `$CA32`, after period word `$C466` is at least 2, the clock
`$C468` is 0, and the score has stayed still. A decided score waits 180
frames. A tied score waits 900 frames, because overtime or a shootout may
still start. This end-of-game check is a heuristic. It has not been
watched through a full on-ice game in this run. After the result is
saved, start the executable again to return to the hub. If the process
ends while a played game is still in progress, reload resolves that game
with its fixed seed and records `reload-sim`.

1 Player uses One - Home or One - Visitor from the user's side. 2 Players
uses Two - Teammates. Whether teammates always control the user's club
when that club is the visitor is unverified.

Schedules are generated to each league's 2025-26 game count. They are not
the official calendars. NHL clubs play 82 games and 4 generated preseason
games that do not count in the standings. The other Core 7 leagues skip
preseason. NHL and KHL use 2-1-0 with an overtime or shootout loss point.
The European leagues use 3-2-1-0. Standings sort by points, then
regulation wins and ROW for the 2-point leagues, wins, a pairwise
head-to-head, goal difference, goals for, and abbreviation. Later official
tiebreakers are not applied. NHL divisions are listed in the season code
because the league JSON has no division field.

Playoffs use each league's 2025-26 shape and trophy name, with a fixed
bracket and no reseeding except where the notes in `season.cpp` say the
format reseeds. Sim results are written to `season.json` beside the
executable before they are shown. The same season seed and game id always
produce the same simulated score.

A desktop check started an NHL season for Anaheim. Setup showed League,
Team, and Start season only. The hub cycled This game through 1 Player,
2 Players, and Sim. Simming Anaheim's preseason game stored `last_choice`
`sim` and `by` `sim`. Relaunching opened the hub with Sim as the default.
CTest on the match-engine build passed `nhl94_world_tests` (92353 checks),
`nhl94_world_linkage_check`, `nhl94_world_recomp_boot`,
`nhl94_world_recomp_team_select`, `nhl94_world_recomp_pregame`,
`nhl94_world_recomp_bugfix`, and `nhl94_world_recomp_rink_art`.

## Roadmap

These Season features are designed for, and the save already has the
control fields they need. They are not implemented in this run.

- Coaching. The human only makes line changes and edits lines. The
  skaters are CPU-controlled. Coaching is 1-player only. A club set to
  Coach would use this mode. v1 does not offer Coach.
- Tecmo Super Bowl-style season. Every club in the league gets a control
  setting of Player, Coach, Computer, or Simulated. If both clubs in a
  game are Player or Coach, Player 1 picks which club is actively played
  and the other club is Computer-controlled for that game only. The
  per-game resolved control records that choice. v1 keeps one Player
  club and Computer for the rest.

## Not in this run

- A drawn home-team center-ice logo. The hide leaves a hook for
  `data/logos/<league>/<ABBR>.png`, and the rink stays plain ice until
  that draw exists.
- Injuries, Dynasty, and affiliates.
- Real club logo images and the original 1994 menu music. The 1994
  team-select banners still show the slot city names when
  `--classic-menus` is on.
- Three stars for injected clubs, a live Continue Playoffs password, runaway speed, and rocket pass.

## Build (core, no ROM)

Linux:

```bash
cmake -S . -B build -DCMAKE_C_COMPILER=gcc -DCMAKE_CXX_COMPILER=g++
cmake --build build
ctest --test-dir build --output-on-failure
```

Windows (Visual Studio 2022):

```bat
cmake -S . -B build -G "Visual Studio 17 2022" -A x64
cmake --build build --config Release
ctest --test-dir build -C Release --output-on-failure
```

## Build the match engine on Windows (after you place the dump)

See `docs/WINDOWS_BUILD.md`. The short form, from Developer PowerShell
for VS 2022, is:

```bat
cmake -S . -B build -G "Visual Studio 17 2022" -A x64 -DNHL94_WORLD_EDITION=ON -DNHL94_ROM_PATH=<path-to-your-ROM>
cmake --build build --config Release
.\build\nhl94recomp-build\Release\NHL94Recomp.exe <path-to-your-ROM> --no-launcher
```

`NHL94.bin` is copied only into the build tree. Do not commit that file.
