# Maintainer review notes

Project name: **NHL '94 World Edition**.

Please review the imported 2025-2026 KHL file. This run never wrote
`NHL94.bin` into git.

The tracked checklist is `docs/UNVERIFIED_PLAYERS.md`.

## What to review next

1. **`docs/UNVERIFIED_PLAYERS.md`.** NHL, SHL, National League, Liiga, DEL,
   Czech Extraliga, and KHL checklists are clear.
2. **KHL JSON** `data/leagues/khl_2025_26.json`: 22 teams, 872 players,
   pyramid `khl`, tier 1, no `promotes_to` or `relegates_to`. Adam Scheel
   (BAR #41) is stored as catches `L` from the HC Barys signing
   announcement.
3. **Czech Extraliga JSON** `data/leagues/extraliga_2025_26.json`: 14 teams,
   481 players, pyramid `czechia`, tier 1, `promotes_to` empty,
   `relegates_to` `maxa_liga`.
4. **DEL JSON** `data/leagues/del_2025_26.json`: 14 teams, 415 players,
   pyramid `germany`, tier 1, `promotes_to` empty, `relegates_to` `del2`.
5. **Liiga JSON** `data/leagues/liiga_2025_26.json`: 16 teams, 601 players,
   pyramid `finland`, tier 1, `relegates_to` `mestis`.
6. **NL JSON** `data/leagues/nl_2025_26.json`: 14 teams, 502 players,
   pyramid `switzerland`, tier 1, `relegates_to` `swiss_league`.
7. **SHL JSON** `data/leagues/shl_2025_26.json`: 14 teams, 470 players,
   pyramid `sweden`, tier 1, `relegates_to` `hockeyallsvenskan`.
8. **NHL JSON** `data/leagues/nhl_2025_26.json`: 32 teams, 1146 players.
9. **Promotion / relegation** and **live dump checks** from earlier
   increments still stand. A league may name a neighbouring tier that is
   not loaded yet.

## Calibrated rating ranges

| Tier | Leagues | WorldAbsolute | Arcade |
|---|---|---|---|
| Top | NHL | 0..6 | 0..6 |
| Next | KHL, SHL, National League | 0..5 | 0..6 |
| One below | Liiga, Czech Extraliga, DEL | 0..4 | 0..6 |

## Example 2025-2026 ratings

Loaded from the imported JSON; ratings are generated from official
2025-2026 stats.

| Player | Club | Season line | WorldAbsolute | Arcade |
|---|---|---|---|---|
| Connor McDavid | Edmonton #97 | 82 GP, 138 points | OA 6, SA 6, PA 6, SK 6 | same |
| Auston Matthews | Toronto #34 | 60 GP, 53 points | OA 4, SA 5, PA 3, SK 5 | same |
| Steven Lorentz | Toronto #18 | 71 GP, 18 points | OA 1, SA 1, PA 1, SK 3 | same |
| Scott Wedgewood | Colorado G #41 | 45 GP, .921 SV% | agility 6, DA 6 | same |
| Joseph Woll | Toronto G #60 | 39 GP, .899 SV% | agility 1, DA 1 | same |
| Oscar Lindberg | Skellefteå #24 | 52 GP, 67 points | OA 5, SA 5, PA 5, SK 5 | OA 6, SA 6, PA 6, SK 6 |
| Jonathan Dahlén | Timrå #54 | 50 GP, 55 points | OA 5, SA 5, PA 4, SK 5 | OA 6, SA 6, PA 5, SK 6 |
| Tobias Normann | Frölunda G #30 | 52 GP, .923 SV% | agility 5, DA 5 | agility 6, DA 6 |
| Gustav Hillström | Brynäs | 27 GP, 1 point | OA 0, passing 0 | OA 0, passing 0 |
| Markus Granlund | Genève-Servette #60 | 49 GP, 54 points | OA 5, SA 4, PA 5, SK 5 | OA 6, SA 5, PA 6, SK 6 |
| Matej Stransky | Davos #44 | 46 GP, 53 points | OA 5, SA 5, PA 4, SK 5 | OA 6, SA 6, PA 5, SK 6 |
| Simon Hrubec | ZSC G #30 | 42 GP, .927 SV% | agility 4, DA 5 | agility 5, DA 6 |
| Marlon Graf | Rapperswil #69 | 52 GP, 5 points | OA 0, SA 1 | OA 1, SA 1 |
| Janis Embacher | Rapperswil #13 | 20 GP, 0 points | OA 0, passing 0 | OA 0, passing 0 |

## NHL import notes

`tools/import_nhl_2025_26.py` reads:

- `https://api-web.nhle.com/v1/roster/<TEAM>/20252026`
- `https://api-web.nhle.com/v1/club-stats/<TEAM>/20252026/2`
- standings on `2026-04-16` to confirm 2025-26 club identity, including
  Utah Mammoth

The season roster snapshot is incomplete and can list later arrivals, so
membership is club-stats first. A roster-only player is kept only when he
did not play 2025-26 NHL games for another club. Jerseys for anyone who
dressed come from that club's 2025-26 boxscore. Names, numbers, and stats
are never invented. Missing handedness uses Left (`L`) and is listed in
`docs/UNVERIFIED_PLAYERS.md`. Jake Livanavage (PIT #57) shoots `L` and is
stored as `LD`. Anton Wahlberg (ANA #24), Maksymilian Szuber (MTL #79,
`LD`), and David Gustafsson (PIT #13) are now in the JSON.

CTest loads the JSON, checks all 32 teams, and encodes / injects every club
into a synthetic 1 MB buffer in both rating modes.

## SHL import notes

`tools/import_shl_2025_26.py` reads the official SHL 2025/2026 regular
season (`ssgtUuid` `iuzqg7dqk9`):

- `https://www.shl.se/api/statistics-v2/layout-info`
- `players_summary` and `goalkeepers_summary`
- `https://www.shl.se/api/gameday/player-stats/<game_uuid>` for jerseys and
  positions
- Swehockey contacts `18263` for 2025-26 arenas and home/away colour names

Handedness missing from SHL is filled only when Slagskott matches the same
name and birth date. If handedness is still unavailable, the player is
kept with Left (`L`) and listed in `docs/UNVERIFIED_PLAYERS.md`.
The 12 previously fallback SHL names are now verified in the JSON.

HV71 is stored as abbrev `HV7` and Örebro as `ORE` so the 2-3 character
NHL '94 abbrev field stays ASCII. Djurgården's 2025-26 home arena is Hovet
(21 of 26 home games). The JSON keeps 470 players.

CTest loads the JSON, checks all 14 teams, and encodes / injects every club
in both WorldAbsolute and Arcade modes.

## NL import notes

`tools/import_nl_2025_26.py` reads the official National League 2025/2026
regular season (API season `2026`, phase `4940`):

- `https://www.nationalleague.ch/api/content/metadata`
- `https://www.nationalleague.ch/api/teams?season=2026&phase=4940`
- `https://www.nationalleague.ch/api/player?season=2026&phase=4940`
- `https://www.nationalleague.ch/api/games?season=2026` and each regular-season
  boxscore, used for the sweater a player actually wore
- SIHF 2025-26 regular-season lineups at
  `https://www.sihf.ch/de/game-center/game/aufstellung/<gameId>` when a
  forward is listed only as F

A dressed player takes the last 2025-26 regular-season boxscore sweater.
The season player list can keep a later or placeholder number, including
99. Handedness, listed position, and weight come from EliteProspects
2025-26 season rosters, then Benchrates when name and birth date match.
If handedness is still unavailable, the player is kept with Left (`L`)
and listed in `docs/UNVERIFIED_PLAYERS.md`. Fallback defencemen are
stored as `LD`.

Abbreviations are 2-3 ASCII characters: Ajoie `AJO`, Ambri `AMB`, Biel
`BIE`, Genève-Servette `GSC`, Kloten `KLO`, Lausanne `LAU`, Lugano `LUG`,
Rapperswil-Jona `SCR`. Lausanne is `LAU` so it does not collide with SHL
Linköping `LHC`. The JSON keeps 502 players. Nils Saladin is in as SCR
#13 `LW`. The seven previously omitted forwards are in with the maintainer's
positions, including Levin Moser as `C` and Gian Keller as `LD`.

CTest loads the JSON, checks all 14 teams, and encodes / injects every NL
club in both WorldAbsolute and Arcade modes, alongside the NHL and SHL
files.

## Liiga import notes

`tools/import_liiga_2025_26.py` reads the official Liiga 2025/2026 regular
season (API season `2026`):

- `https://liiga.fi/api/v2/standings?season=2026`
- `https://liiga.fi/api/v2/games?tournament=runkosarja&season=2026`
- `https://liiga.fi/api/v2/players/info?fromSeason=2026&toSeason=2026&tournament=runkosarja`
- `https://liiga.fi/api/v2/players/stats/summed/2026/2026/runkosarja/true?dataType=basicStats`
- `https://liiga.fi/api/v2/players/stats/summed/2026/2026/runkosarja/true?dataType=basicStatsGk`

A season jersey of 0 is treated as missing. If that player dressed, the
importer takes the sweater from his last 2025-26 regular-season game
lineup. Handedness, position, and weight come from the same official bio
feed. If handedness is still unavailable, the player is kept with Left
(`L`) and listed in `docs/UNVERIFIED_PLAYERS.md`.

Abbreviations are 2-3 ASCII characters: HIFK `IFK`, Kiekko-Espoo `KES`,
Kärpät `KAR`, Ässät `ASS`. Home arenas are the 2025-26 rinks from the
official game feed, including Tampereen Kansi Areena for both Ilves and
Tappara. The JSON keeps 601 players. The six previously omitted roster
players are in with the maintainer's 2025-26 jerseys.

Sample 2025-26 Liiga ratings:

| Player | Club | WorldAbsolute | Arcade |
|---|---|---|---|
| Benjamin Rautiainen | TAP #78 | OA 4, SA 4, PA 4, SK 4, DA 4 | OA 6, SA 6, PA 6, SK 6, DA 6 |
| Mikael Ruohomaa | LUK #93 | OA 4, SA 3, PA 4, SK 4, DA 2 | OA 6, SA 4, PA 6, SK 6, DA 4 |
| Christian Heljanko | TAP G #30 | agility 3, DA 3, puck control 3 | agility 5, DA 5, puck control 5 |
| Juuso Pulli | JYP #2 | 52 GP, 2 points, OA 0, PA 0 | OA 1, PA 0 |

CTest loads the JSON, checks all 16 teams, and encodes / injects every Liiga
club in both WorldAbsolute (0-4) and Arcade (0-6) modes, alongside the NHL,
SHL, and NL files.

## DEL import notes

`tools/import_del_2025_26.py` reads the official 2025-26 PENNY DEL
Hauptrunde pages:

- `https://www.penny-del.org/statistik/saison-2025-26/hauptrunde/playerstats/basis`
- `https://www.penny-del.org/statistik/saison-2025-26/hauptrunde/playerstats/schuesse`
- `https://www.penny-del.org/statistik/saison-2025-26/hauptrunde/goaliestats/basis`
- `https://www.penny-del.org/statistik/spielerdetails/hauptrunde-2526/<player>/details`

Club membership, jerseys, and regular-season stats come from those pages.
A complete official bio supplies handedness and weight. An incomplete bio
is not used as a handedness source. Specific forward slots come from the
EliteProspects 2025-26 season rosters, passed with `--ep-dir`. A forward
listed only as F stays on the roster and is written to
`docs/UNVERIFIED_PLAYERS.md`.

The 2025-26 season had 14 clubs and 52 regular-season games each. Places
1-6 entered the playoffs and places 7-10 entered the pre-playoffs.
Kölner Haie won the regular season. Eisbären Berlin won the championship.
Dresdner Eislöwen finished last and were relegated to DEL2. The JSON keeps
415 players. Abbreviations are the official 3-letter codes, including
Köln `KEC`, München `RBM`, and Bremerhaven `BHV`.

CTest loads the JSON, checks all 14 teams, and encodes / injects every DEL
club in both WorldAbsolute (0-4) and Arcade (0-6) modes, alongside the NHL,
SHL, NL, and Liiga files.

## Czech Extraliga import notes

`tools/import_extraliga_2025_26.py` reads the official 2025-26 Tipsport
Extraliga pages:

- `https://www.hokej.cz/tipsport-extraliga/roster?roster-filter-season=2025&roster-filter-competition=7397`
- `https://www.hokej.cz/tipsport-extraliga/player-stats/detailni?stats-filter-season=2025&stats-filter-competition=7397`
- `https://hokejovyzapis.cz/pdf/print/cs-html/?hokejczId=<game>`

Season rosters supply club membership, handedness, and weight. Regular-season
stats come from the same site. Jerseys come from the official 2025-26 game
sheets, using the last sweater the player wore for that club. A roster
number fills in when the player never dressed. Official positions are
goalie, defence, and forward. A forward stays on the roster and takes `C`
when the official faceoff count is high, otherwise the forward slot the
club needs most. Defence uses `LD` or `RD` from the shooting hand.

The 2025-26 season had 14 clubs and 52 regular-season games each. Places
1-4 entered the quarterfinals and places 5-12 entered the preliminary
round. HC Dynamo Pardubice won the regular season with 99 points and beat
HC Oceláři Třinec 4-2 in the final. Roman Červenka led the regular season
with 60 points. Nick Malík led qualified goalies with a 1.65 GAA and
.929 save percentage. HC VERVA Litvínov finished 14th and beat HC Dukla
Jihlava 4-1 in the relegation series, so the club stays in the Extraliga.
The JSON keeps 481 players. Abbreviations are the official 3-letter codes,
including Pardubice `PCE`, Kometa `KOM`, and Mountfield `MHK`.

CTest loads the JSON, checks all 14 teams, and encodes / injects every
Extraliga club in both WorldAbsolute (0-4) and Arcade (0-6) modes,
alongside the NHL, SHL, NL, Liiga, and DEL files. Each match lineup is
26 players with unique jerseys.

## KHL import notes

`tools/import_khl_2025_26.py` reads the official 2025-26 KHL pages for
tournament 1369:

- `https://en.khl.ru/stat/players/1369/`
- `https://en.khl.ru/rest/standings/regular/`
- `https://en.khl.ru/rest/players/profile/`
- `https://en.khl.ru/calendar/1369/`

Club stats supply membership, jerseys, positions, and regular-season
stats. A traded player stays with the club that recorded the most
regular-season games. Handedness and weight come from the official player
profile. The profile jersey is the current-season number and is not used.
Goalie handedness is the catching-glove hand. Adam Scheel (BAR #41) is
stored as catches `L` from HC Barys's 18 September 2025 signing
announcement, which lists Catch: Left. A forward stays on the roster and
takes `C` when the official faceoff count is high, otherwise the forward
slot the club needs most. Defence uses `LD` or `RD` from the shooting hand.

The 2025-26 season had 22 clubs and 68 regular-season games each. HC Vityaz
did not play, and the Shanghai Dragons replaced Kunlun Red Star. Metallurg
Magnitogorsk won the Continental Cup with 105 points. Lokomotiv Yaroslavl
finished third and beat Ak Bars 4-2 in the Gagarin Cup final. Daniil
Isayev was the playoff MVP. Sam Anas led the regular season with 89
points. Artemy Pleshkov posted a .939 save percentage in 32 games, and
Dmitry Gamzin posted a .938 save percentage in 40 games.
The JSON keeps 872 players. Abbreviations are the official 3-letter codes,
including Metallurg `MMG`, Dinamo Minsk `DMN`, Dynamo Moscow `DYN`, and
the Shanghai Dragons `SHD`.

CTest loads the JSON, checks all 22 teams, and encodes / injects every KHL
club in both WorldAbsolute (0-5) and Arcade (0-6) modes, alongside the
NHL, SHL, NL, Liiga, DEL, and Czech Extraliga files. Each match lineup is
26 players with unique jerseys. All 126 Core 7 clubs pass.

## Promotion and relegation

Team `id` is independent of the club's current league. `Team::league_id` is
the membership field and is rewritten by the helpers.

Each `League` can carry:

- `pyramid_id` — country/pyramid key (`sweden`, `nhl`, ...). Moves across
  different non-empty pyramid IDs are rejected.
- `tier` — 1 is the top flight.
- `promotes_to` / `relegates_to` — league IDs of the neighbouring tiers.

`move_team(db, team_id, dest_league_id)` relocates one club.
`swap_teams(db, team_a, team_b)` exchanges two clubs between their current
leagues, which is the usual up-and-down pair. Colours, arena, and roster
stay on the `Team` object. NHL is modelled as a closed pyramid
(`pyramid_id = "nhl"`, no promotion links). SHL in the sample fixture uses
`pyramid_id = "sweden"` so a later HockeyAllsvenskan tier can link in.

## Dump identity

| Item | Value |
|---|---|
| File | 1 MB headerless Genesis dump |
| CRC32 | `9438F5DD` |
| Serial | `GM T-50656 -00` |
| Header title | `NHL Hockey '94` |

## Verified team-block layout

Team pointer table is at `$30A`. Team *t* is the longword at `$30E + t*4`.
All 28 original blocks decoded cleanly.

Every original block uses the same relative header:

| Header | Offset | Points at |
|---|---|---|
| +0 | `$0092` | player list |
| +2 | `$000C` | palette (64 bytes: home line, then away line) |
| +4 | varies | four length-prefixed strings |
| +6 | `$0052` | lineup (8 lines x 8 bytes) |
| +8 | `$004C` | roster-info (4 bytes) |
| +`$A` | `$0050` | attribute-count word |

Original blocks occupy `$00037E`..`$005576`. Slot sizes range from 582
bytes (Anaheim) to 794 bytes (Detroit).

### a) Free / scratch region around `$0E0000`

`$0E0000` is **live ROM data**, not unused padding. The bytes there are
not `0xFF`, and the pointer table near `$0410` references addresses inside
`$0E0000`..`$0EFFFF`. Injection must not write there.

The only large unused run on this dump is the `0xFF` tail
**`$0FFB10`..`$0FFFFF` (1264 bytes)**. Auto injection (`scratch_offset = 0`)
now:

1. Overwrites the target team slots in place when each encoded block fits
   in that slot's original size, keeping the original pointers.
2. Otherwise writes both blocks into the `$0FFB10` tail if they fit.
3. Otherwise, when the buffer includes the runtime map past `$100000`,
   writes the full blocks at `$100000`. NHL94Recomp's `g_rom` is 4 MB and
   `gbus_read16` returns `g_rom[a]` for every address below `$400000`,
   with no 1 MB mirror. The game's team-data pointer is a full 32-bit
   address, and a headless team-select run stored `$100000` / `$100364`
   and printed Saint Petersburg and Toronto.
4. Otherwise drops the lowest-priority match players, never below 6 per
   club, until both blocks fit the tail. A 1 MB buffer still takes this
   path. Full 26-man Core 7 blocks are larger than the original slots,
   and SKA plus Toronto encode to 1682 bytes. A caller-supplied scratch
   offset still injects the full 26-man subset.

The Genesis header checksum and NHL '94's boot longword sum both cover
only the 1 MB cartridge image. Expanded placement changes that image at
the slot pointers and the checksum bytes. `$0E0000` stays untouched.

A one-off local check injected the sample Toronto and Montreal clubs into
a **copy** of the dump. Both encoded blocks fit in the original Anaheim
and Boston slots, so the pointers stayed `$005330` / `$000966`, `$0E0000`
was unchanged, and the original `/tmp/NHL94.bin` file was not modified.

### b) Home / away palette line map

There is **no 12-byte palette prefix**. The palette block starts at team
`+$0C` with the home CRAM line (32 bytes). The away line starts at
palette `+$20` (team `+$2C`).

Shared slots on every original team, home and away:

| CRAM index | Word | Role |
|---|---|---|
| 0 | `0EE8` | ice / transparent |
| 1 | `0222` | dark grey / shadow |
| 2 | `0000` | black |
| 6 | `088C` | skin |
| 7 | `066A` | skin shadow |
| 14 | `048C` | shared trim |
| 15 | `0A84` | shared trim |

Team-specific slots, confirmed against Calgary's home line and the
nhl94.com ice-logo palette test:

| CRAM index | Role |
|---|---|
| 3-5 | pants fade: main, lighter, darker |
| 8 | pants stripe and elbow trim |
| 9 | shoulder trim, waist stripe, top sock stripe |
| 10 | shoulder, elbow, and sock |
| 11-13 | jersey and helmet fade: main, lighter, darker |

`SetTeamColors` copies the home club's first line for the home team and
the away club's second line for the away team. The encoder writes
`home_color` on the home line and `away_color` on the away line. Pants
come from `pants_color`, or from `home_color` when that field is omitted,
and the same pants colour is written on both lines. Stripes use
`accent_color` when it differs from the jersey, otherwise the other of
the home/away pair. Socks use the pants colour. Toronto stores blue pants
`[0, 32, 91]`. SKA stores dark pants `[0, 51, 141]`.

The centre-ice logo is the home team's 24-tile 4bpp graphic, and those
tiles index this same 16-colour line. Anaheim's 1994 logo uses indices
0, 2, 7, 8, 9, 11, 12, 13, and 14. Boston's uses 0, 1, 2, 5, 6, 8, 9,
10, 11, 12, 13, and 15. There is no separate ice-logo palette in the
team block. Setup-screen logos have their own palettes near `$F8BF4`;
those are not the ice logo. Changing uniform entries therefore recolours
the 1994 logo. The shared entries stay at the original constants, and
the jersey and pants fades stay ordered, so the old logo keeps its
contrast. Giving the logo its own colours is a Phase 1 constraint: that
pass needs either new logo art drawn for the club line, or a rink change
that loads a separate CRAM line. Until then, uniform colours take
priority.

### c) Lineup bytes

The lineup at header `+$52` is eight records of eight bytes:

```
01  LD RD LW C RW extra  00
```

`01` is a constant marker, not a goalie index. The six indexes are roster
pnums. Goalies stay at the front of the player list and are not listed in
these lines. The eight records are best line, scoring 1, scoring 2,
checking, power play 1, power play 2, penalty kill 1, penalty kill 2.

The encoder writes eight copies of a starting six built from LD, RD, LW,
C, RW, and an extra skater.

### d) Attribute-count word and team / player records

`CountRatingNibbles` (`$009F40`) returns the 1-based index of the last
non-zero nibble of the word at header `+$A`. On this dump that value
equals the team's goalie count for all 28 clubs (for example Anaheim
`D600` -> 2, Buffalo `B250` -> 3, All-Stars East `CBC0` -> 3).

Roster-info byte 3's high nibble is **not** the goalie count. Anaheim's
roster-info is `07021397` (high nibble 9) with two goalies.

Player records: length-prefixed name, then 8 attribute bytes, list
terminated by length word `2`. Name padding is even-only: an even letter
count has **no** pad byte (`Guy Hebert`, 10 letters, length word 12); an
odd letter count gets one `00` pad. All 684 original player names and all
team strings follow that rule.

Goalies are the first *N* players. Their attribute bytes 4 and 5 are
`00 00` or `01 00`. JSON `handedness` for a goalie is the catching-glove
hand: `L` (catches Left / regular) packs byte 4 as `00`, and `R` (catches
Right / full right) packs byte 4 as `01`. On CRC32 `9438F5DD`, Grant Fuhr,
Tom Barrasso, and Patrick Roy are original full-right examples. Skaters
pack checking in the high nibble of byte 4.

Team names are **four** length-prefixed strings: city, abbreviation,
nickname, arena. All-Star nicknames are empty (length word 2).

## One-off live-dump check (not in CTest)

CTest still runs without a ROM. After the encoder fixes, a local program
linked against `libnhl94_world.a`:

- confirmed CRC32 `9438F5DD`
- decoded all 28 original teams (city, abbrev, nickname, arena, roster,
  goalie count, shared palette slots)
- injected sample Toronto / Montreal into a copy of the dump and decoded
  them back (Joseph Woll / Auston Matthews / Montreal roster)
- left `$0E0000` and `/tmp/NHL94.bin` unchanged

## Remaining items

1. **Checksum.** NHL '94 does not use the Genesis header word at `$00018E`
   for its red-screen check. Boot calls `Calc_Checksum` at `$0FFAC0`, which
   sums big-endian longwords from `$000000` for `$3FEB0` longs, skips the
   long at `$00018C`, and compares the sum with `$8AB9F121`. That immediate
   is baked into the recompiled C. Team-pointer writes at `$00030E` change
   the sum; the free tail at `$0FFB10` is outside the summed range.
   Injection restores the pre-injection sum by writing a compensation
   longword at the `$FF` pad `$01AD98`, then refreshes `$00018E`. The
   recompiled compare still sees `$8AB9F121`. NHL94Recomp CRC-checks the
   original dump at load; both repairs mutate only the in-memory `g_rom`
   image.
2. **Roster-info bytes 0-3.** Team simulation nibbles. The encoder writes
   four zero bytes; original values are preserved only when a later pass
   copies them.
3. **GameSpec field set.** Match the pinned NHL94Recomp submodule, not the
   latest engine header.

## How the adapter is meant to hook in

See `src/engine/nhl94_spec_adapter.c` and `examples/nhl94_spec_hook.c`.

After the runner loads your dump into `g_rom`:

```c
nhl94_world_load_json(...);
nhl94_world_inject_match(g_rom, 0x100000, "tor", "mtl", 0, 1, 0, ...);
nhl94_world_apply_wram(g_ram, 0x10000, 0, 1, ...);
```

## Windows build once `NHL94.bin` is in place

See `docs/PROGRESS.md`. Core tests do not need the dump. The match-engine
target needs VS 2022, CMake, SDL2 (bundled by the engine on Windows), your
dump, and an NHL94Recomp checkout with its `segagenesisrecomp` submodule.
