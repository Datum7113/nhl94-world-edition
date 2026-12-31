# NHL '94 World Edition

Free, non-commercial fan project that extends Sega Genesis *NHL Hockey '94*
so a native Windows build can cover the world's top-tier professional
leagues, starting with 2025-2026 rosters, jersey numbers, ratings, team
colours, cities, and promotion/relegation between divisions.

## Disclaimer

This is a free, non-commercial fan project. It is not affiliated with or
endorsed by Electronic Arts, the NHL, the NHLPA, the KHL, the SHL, the
National League, Liiga, the Czech Extraliga, the DEL, or any club. All
trademarks belong to their owners.

You must supply your own legally obtained NHL '94 (Genesis) ROM. This
repository does not distribute a ROM, `NHL94.bin`, or the original game
code. A local build translates that ROM into native code. Do not share
the built executable or any other build output. Everyone builds locally
from their own dump.

The expected USA/EU dump is 1,048,576 bytes, CRC32 `9438F5DD`.

## What this repository contains

The on-ice match engine is [Mhopkinsinc/NHL94Recomp](https://github.com/Mhopkinsinc/NHL94Recomp)
(PolyForm Noncommercial 1.0.0), pinned at commit
`8bab2505b2de77c140ceacdab887eddeb31468c8`, on the
[segagenesisrecomp](https://github.com/Mhopkinsinc/segagenesisrecomp) engine
at `c4864274f9233ea08ef7996cb589d1c028663598`. This project adds the
world-league database, rating mapper, promotion/relegation helpers, and
ROM/WRAM team-injection layer around that engine. Upstream sources are
fetched at build time and are not vendored here.

See `docs/PROGRESS.md`, `docs/MAINTAINER_REVIEW.md`, `docs/WINDOWS_BUILD.md`,
and `CREDITS.md` for architecture, verified ROM offsets, the Windows build,
and credits.

## Play a match

A normal launch opens the World Edition main menu. The top of that menu
follows the 1994 setup screen: Team 2, the away club, is the left banner,
and Team 1, the home club, is the right banner. Each banner shows the
city, the club name, the league, and a logo slot.

Up and Down move between rows. Left and Right change the highlighted
value. On a team row, Left and Right step through the clubs in that
row's current league. Enter or A on a team row opens the Team Menu,
where you pick a league and then a club. The Team Menu shows the
highlighted club's badge in the top-right corner. Enter or A on Start
Game injects the two clubs and opens the 1994 pre-game screen, where
you can start the match, change the goalie, or edit lines.

Until a logo pack is added, each badge is drawn from the club colours
and the three-letter abbreviation. A later PNG at
`data/logos/<league>/<ABBR>.png` replaces that badge with no code change.
The 1994 NHL logos are not used for World Edition clubs.

In the game, the arrow keys move, Enter is Start, and Z, X, and C are
A, B, and C.

Play Mode also offers Season. Season setup picks a league and a club.
The season hub then plays that club through preseason, the regular season,
and the playoffs. Before each of that club's games, choose 1 Player,
2 Players, or Sim. The last choice is the default for the next game.
Each finished game records whether it was played 1 Player, played
2 Players, or simulated. The save also stores each club's control
setting. v1 marks the chosen club Player and every other club Computer,
and each game records the control used for that game. Every other game
is simulated. A simulation is written to `season.json` before the result
is shown. Start the game again after a played match to return to the hub.

`--classic-menus` restores the EA logo, title, and 1994 setup screens.
Classic Quirks defaults to Off, which fixes the verified 1994 gameplay
bugs. On restores the original behavior. `--classic-quirks` turns it On.
`--quick-start` skips the World Edition menu and uses the clubs and
options from the command line or `world_edition.ini`. `--world-off`
boots the unmodified 1994 game.

Windows build and run steps are in `docs/WINDOWS_BUILD.md`.

## Build the core library and tests (Linux or Windows, no ROM required)

```bash
cmake -S . -B build
cmake --build build
ctest --test-dir build --output-on-failure
```

On Windows with Visual Studio 2022, use Developer PowerShell for VS 2022:

```bat
cmake -S . -B build -G "Visual Studio 17 2022" -A x64
cmake --build build --config Release
ctest --test-dir build -C Release --output-on-failure
```

## Feedback

Report bugs and roster corrections on
[GitHub Issues](https://github.com/Datum7113/nhl94-world-edition/issues).
Use [GitHub Discussions](https://github.com/Datum7113/nhl94-world-edition/discussions)
for questions and other notes.

## License

PolyForm Noncommercial 1.0.0. See `LICENSE`.

The match engine is NHL94Recomp and segagenesisrecomp, both PolyForm
Noncommercial 1.0.0. Those sources are fetched at build time and are not
stored in this repository. PNG logo loading uses miniz 2.2.0, which is
public domain. This repository does not include `NHL94.bin` or any other
ROM dump, and it does not include the 1994 logo art.
