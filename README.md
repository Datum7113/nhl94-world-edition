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

## Next up

**Next up on main: rink sizes.** Each club will play on its real home
rink. All Core 7 rinks are 60 m long, with widths from 26 m (NHL size)
to 30 m (international), and many European rinks in between. The goal is
exact per-arena widths. If that needs more engine work, three presets
may land first: NHL 26 m, In between about 28 m, and International 30 m.

Season mode is in testing on the `season-mode` branch.

## What this repository contains

The on-ice match engine is [Mhopkinsinc/NHL94Recomp](https://github.com/Mhopkinsinc/NHL94Recomp)
(PolyForm Noncommercial 1.0.0), pinned at commit
`8bab2505b2de77c140ceacdab887eddeb31468c8`, on the
[segagenesisrecomp](https://github.com/Mhopkinsinc/segagenesisrecomp) engine
at `c4864274f9233ea08ef7996cb589d1c028663598`. This project adds the
world-league database, rating mapper, promotion/relegation helpers, and
ROM/WRAM team-injection layer around that engine. Upstream sources are
fetched at build time and are not vendored here.

See `docs/PROGRESS.md`, `docs/EXPANSION_PLAN.md`, `docs/MAINTAINER_REVIEW.md`,
`docs/WINDOWS_BUILD.md`, and `CREDITS.md` for architecture, the league
expansion order, verified ROM offsets, the Windows build, and credits.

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

`--classic-menus` restores the EA logo, title, and 1994 setup screens.
Classic Quirks defaults to Off, which fixes the verified 1994 gameplay
bugs. On restores the original behavior. `--classic-quirks` turns it On.
`--quick-start` skips the World Edition menu and uses the clubs and
options from the command line or `world_edition.ini`. `--world-off`
boots the unmodified 1994 game.

Windows build and run steps are in `docs/WINDOWS_BUILD.md`.

## Roadmap

**Next up on main: rink sizes.** Each club will play on its real home
rink. All Core 7 rinks are 60 m long, with widths from 26 m (NHL size)
to 30 m (international), and many European rinks in between. The goal is
exact per-arena widths. If that needs more engine work, three presets
may land first: NHL 26 m, In between about 28 m, and International 30 m.

Season mode is in testing on the `season-mode` branch.

League expansion follows `docs/EXPANSION_PLAN.md`. Leagues are added in
tier order, and within a tier by 2025-26 average crowd. After rink sizes,
the next league is the ICE Hockey League.

Future features:

- IIHF category: World Championship with the top division and Division I
  promotion and relegation; an Olympic tournament; and the Olympic-year
  versus non-Olympic-year difference. An Olympic year has a February
  Olympic break with NHL players. The World Championship is every spring
  and uses only NHL players whose clubs have been eliminated.
- Modern rules review (planned): review rule changes since 1993-94 per
  league and add a Rules setting, Modern (default) or 1994. Items include
  no ties and shootouts; 5-minute 3-on-3 regular-season overtime (NHL,
  and European leagues also 3-on-3 with 3-2-1-0 points); the overtime-loss
  point; 2005 line changes and the goalie trapezoid, done with the
  rink-size work because they move the lines; the two-line pass removed;
  the team that ices cannot change lines; hybrid icing; delay of game for
  the puck over the glass; overtime penalties that give 4-on-3 or 5-on-3;
  and playoff overtime that stays 20-minute 5-on-5 sudden death.
  League-by-league details still need research. Slapshots stay prominent,
  even though they are rarer in today's game.
- Fighting (planned): NHL '94 dropped fights after NHLPA '93. Add them
  back with per-league penalty rules, a fight-frequency modifier from
  real fights-per-game data where available, a user slider, and an on/off
  toggle. A new fight animation is needed. NHL majors are typically 5
  minutes; most European and IIHF-rule leagues use a game misconduct or
  match penalty; the KHL sits in between.
- Arena audio (planned): PC-side clips at organ moments, one folder per
  team or league. North American clubs get organ music. European clubs
  get chants, drums, or brass-band sets. Ship only original, traditional,
  or public-domain audio. Users can add their own clips.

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
