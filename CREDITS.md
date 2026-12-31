# Credits

NHL '94 World Edition is a free, non-commercial fan project. The notes
below name the software, data, and research this repository actually uses.
Community material was reimplemented from documented behavior. No code was
copied from those sources.

## Match engine

- [NHL94Recomp](https://github.com/Mhopkinsinc/NHL94Recomp), pinned at
  `8bab2505b2de77c140ceacdab887eddeb31468c8`. PolyForm Noncommercial 1.0.0.
- [segagenesisrecomp](https://github.com/Mhopkinsinc/segagenesisrecomp),
  pinned at `c4864274f9233ea08ef7996cb589d1c028663598`. PolyForm
  Noncommercial 1.0.0.

Those trees are fetched at build time. They are not stored in this
repository. A local build also translates the user's NHL '94 ROM. That
translated code is not distributed here.

## Bundled libraries and font

- miniz 2.2.0, public domain, in `third_party/miniz`. Used to read PNG
  club logos.
- The World Edition menu and Team Menu use a built-in 5x7 bitmap font in
  `src/engine/team_picker.cpp`. No separate font file is bundled.

## League data

2025-2026 rosters, jerseys, and stats were imported from these sources.
The importer scripts in `tools/` record the exact endpoints.

- NHL: official NHL API, including club rosters and boxscores.
- SHL: official SHL site API and 2025/2026 gameday boxscores. Missing
  handedness is filled from Slagskott only when the name and birth date
  match.
- National League: official nationalleague.ch API and boxscores.
  Handedness, position, and weight come from EliteProspects 2025-26
  season rosters, then Benchrates when the name and birth date match.
  A forward listed only as F can take a specific position from SIHF
  2025-26 regular-season lineups.
- Liiga: official Liiga API at `liiga.fi`.
- DEL: official penny-del.org pages and player bios. Specific forward
  slots, and incomplete bios, come from EliteProspects 2025-26 season
  rosters.
- Czech Extraliga: official hokej.cz rosters and stats, with jersey
  numbers from hokejovyzapis.cz game sheets.
- KHL: official en.khl.ru stats, standings, and player profiles.

## Community research

Reimplemented from documented behavior:

- nhl94.com forums
- NHL94MatchViewer `docs/GENESIS_MECHANICS.md`
- Chaos81/nhl94-patches
- jdc patch notes
- the ROM Bot 4.2 thread
- Adam Catalyst 2025 Edition notes
