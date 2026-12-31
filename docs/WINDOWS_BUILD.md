# Windows build and run

This builds the NHL94Recomp match engine with the world-league injector.
The repository never contains `NHL94.bin` or the C that the recompiler
emits from that dump. A finished build contains code translated from your
ROM. Do not share that executable. Build it locally.

## Prerequisites

Install these once:

```bat
winget install --id Microsoft.VisualStudio.2022.Community -e --override "--wait --add Microsoft.VisualStudio.Workload.NativeDesktop --includeRecommended"
winget install --id Git.Git -e
winget install --id Kitware.CMake -e
```

Visual Studio 2022 Community with the Desktop development with C++
workload is enough. Git for Windows clones the pinned NHL94Recomp commit
and applies `patches/nhl94_world_edition.patch`. CMake can also be the
copy bundled with Visual Studio.

SDL2 is already bundled with NHL94Recomp for the Windows build, so a
separate SDL2 install is not required.

You also need your own legally obtained USA/EU *NHL Hockey '94* dump:
1,048,576 bytes, CRC32 `9438F5DD`. Keep it outside this repository.

NHL94Recomp is fetched from
`https://github.com/Mhopkinsinc/NHL94Recomp` at commit
`8bab2505b2de77c140ceacdab887eddeb31468c8`, with engine submodule
`segagenesisrecomp` at `c4864274f9233ea08ef7996cb589d1c028663598`.
Both are PolyForm Noncommercial 1.0.0.

## Build

Open **Developer PowerShell for VS 2022**, then:

```bat
git clone https://github.com/Datum7113/nhl94-world-edition.git
cd nhl94-world-edition
cmake -S . -B build -G "Visual Studio 17 2022" -A x64 -DNHL94_WORLD_EDITION=ON -DNHL94_ROM_PATH=<path-to-your-ROM>
cmake --build build --config Release
```

Replace `<path-to-your-ROM>` with the full path to your dump, for example
`<your-folder>\NHL94.bin`.

After a source update, `git pull` and the same build command are enough.
The existing `build` directory does not need to be deleted. Reconfigure
once if CMake has not yet seen the rink-art source. Later rebuilds do
not need a clean cache. Build the default target, not only `NHL94Recomp`,
so CMake recopies `data\leagues\` and `data\logos\` next to the executable.

CMake clones the pinned upstream tree into `build\nhl94recomp-src`,
applies the small hook patch there, and copies your dump to
`build\nhl94recomp-src\game\NHL94.bin`. That copy stays inside the build
directory. Do not commit `build\`.

The executable is:

```bat
.\build\nhl94recomp-build\Release\NHL94Recomp.exe
```

The build also copies `world_edition.ini`, `data\leagues\`, and
`data\logos\` next to that executable.

If you already have an NHL94Recomp checkout with its submodules, pass
`-DNHL94_RECOMP_ROOT=<path-to-NHL94Recomp>`. CMake copies that checkout
into the build tree and patches the copy.

## Run

```bat
.\build\nhl94recomp-build\Release\NHL94Recomp.exe <path-to-your-ROM> --no-launcher
```

That opens the World Edition main menu. `world_edition.ini` next to the
executable supplies the last picks. The stock picks are KHL SKA at home
and NHL Toronto away. CLI flags override the ini file.
`--rating-mode arcade` selects LeagueRelative ratings.

On the main menu, Up and Down move, Left and Right change the
highlighted row, Enter or A selects, and Esc or B goes back. Team 2,
the away club, is the left banner. Team 1, the home club, is the right
banner. Each banner has a logo slot. On a team row, Left and Right
change the club inside the current league, and Enter or A opens the
Team Menu. The Team Menu lists leagues, then clubs, and shows the
highlighted club badge in the top-right corner. Start Game opens the
1994 pre-game screen.

In the game, the arrow keys move, Enter is Start, and Z, X, and C are
A, B, and C. The 1994 on-ice names stay ASCII. Club names keep their
UTF-8 letters in the World Edition menu and the Team Menu.

To prefill SKA vs Toronto and still use the menu:

```bat
.\build\nhl94recomp-build\Release\NHL94Recomp.exe <path-to-your-ROM> --no-launcher --home-league khl --home SKA --away-league nhl --away TOR --rating-mode world
```

Season is on the Play Mode row. Choose a league and a club, then use the
hub. Setup does not ask for 1 Player or 2 Players. Before each of your
club's games, Left and Right on This game choose 1 Player, 2 Players, or
Sim. The last choice is the default for the next game. After a played
game, close the window and start the same executable again to return to
the hub. The season save is `season.json` next to the executable.
Delete that file to start a different season from a fresh setup. An
existing save opens the hub when the executable starts, and Start Game
on Season continues that save.

`--quick-start` skips the menu and goes to the pre-game screen.
`--no-picker` does the same. `--classic-menus` restores the 1994 title
and setup screens, including the earlier club picker.

```bat
.\build\nhl94recomp-build\Release\NHL94Recomp.exe <path-to-your-ROM> --no-launcher --quick-start
.\build\nhl94recomp-build\Release\NHL94Recomp.exe <path-to-your-ROM> --no-launcher --classic-menus
```

To boot the unmodified 1994 game for an A/B check, add `--world-off`:

```bat
.\build\nhl94recomp-build\Release\NHL94Recomp.exe <path-to-your-ROM> --no-launcher --world-off
```

The same boot happens when `world_edition.ini` contains `world_edition=off`.
`--world-off` wins over the ini file.

Classic Quirks defaults to Off, which keeps the verified 1994 gameplay
fixes. Turn the original behavior back on with the menu row, with
`classic_quirks=on` in `world_edition.ini`, or with `--classic-quirks`.

Injection rewrites team pointers inside the range NHL '94 sums at boot.
The injector restores that longword sum in memory so the game does not
stop on the checksum-fail red screen. The dump file on disk is unchanged.

On startup the runner prints a line like:

```text
world edition: khl SKA vs nhl TOR (world) injected into slots, 26 and 26 players, blocks $100000 and $100364
```

The two clubs replace NHL '94 slots 0 and 1. An unknown abbreviation
stops the run and lists the valid abbreviations for that league.

## What to test first

1. Confirm the main menu shows Toronto on the left banner and SKA on the
   right banner, each with a colour badge.
2. Choose Start Game. The pre-game screen should open. SKA should wear
   dark pants and Toronto blue pants. Both banners should be solid black
   with Toronto and Saint Petersburg in white, and the 1994 slot logos
   blank. After the faceoff, center ice should be plain ice, with the
   red line, circle, and dot still drawn. The scoreboard should still
   say TOR and SKA.
3. Play a period and confirm both clubs dress 26 players and the game stays up.
4. Relaunch with `--home ZZZ` and confirm the error lists the KHL
   abbreviations.

## Limits of this increment

- Full 26-man blocks do not fit the 1 MB cartridge's verified free tail.
  The hooked runner writes them at `$100000` in the 4 MB `g_rom` map.
  A plain 1 MB inject still shrinks the roster.
- World Edition play hides the 1994 center-ice logo and the pre-game
  slot banners. A real home logo at `data/logos/<league>/<ABBR>.png` is
  not drawn on the ice yet. `--world-off` and `--classic-menus` keep the
  1994 art. The World Edition menu uses generated colour badges, not the
  1994 logos.
- The World Edition main menu replaces the 1994 title and setup screens.
  `--classic-menus` brings those screens back. The original 1994 menu
  music is not wired up yet.
- A league with more clubs than the Team Menu can show scrolls with Up
  and Down.
