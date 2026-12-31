# Expansion plan

Decided league-expansion order for NHL '94 World Edition, 31 December 2026.
Core 7 leagues already in the repository stay as they are. Later leagues
follow this order.

## Rules

- Leagues are added strictly in **tier order**. Within a tier, leagues are
  ordered by **fanbase**, using the 2025-26 average regular-season crowd.
- **Tier 1** is the top national or regional leagues stronger than the best
  AAA / Division-2 league anywhere. That benchmark is the AHL, world #5.
- **Tier 2** is the top leagues stronger than the best AA / Division-3
  league. That benchmark is the ECHL, world #12. After those top leagues,
  Tier 2 adds the AAA / Division-2 leagues of Tier-1 countries.
- **Tier 3** is the remaining top leagues, then the lower rungs: the ECHL,
  and the Division-2 leagues of Tier-2 countries.
- Each later tier continues the same pattern.
- Skill ranks come from the Hockey Worldwide league rankings (February
  2025). Crowd figures come from Euro Hockey Clubs 2025-26, European
  Hockey Agency, the ECHL, and the NCAA.
- College: each college division is its own tier. NCAA Division I is
  Tier 3. NCAA Division II and Division III are grouped one tier below
  that. U Sports is one level, placed in Tier 3. Canadian lower college
  leagues, such as the ACAC, sit one rung below U Sports.
- A league without usable data may ship as a **roster-only pool** for
  call-ups and send-downs, rather than as playable teams.
- Missing information is flagged per league in the **Manual work needed**
  column, to be filled in by hand. Unverified handedness keeps the existing
  policy: fallback Left (`L`), logged in `docs/UNVERIFIED_PLAYERS.md`.
- Leagues already added out of this order are fine.

## Order

| # | League | Tier | Skill rank | Avg crowd | Status | Data source | Handedness | Manual work needed |
|---|---|---|---|---|---|---|---|---|
| 1 | NHL | 1 | 1 | 17,628 | done | Official NHL API | Verified; fallback L | — |
| 2 | KHL | 1 | 2 | 7,870 | done | en.khl.ru club stats and player profiles | Verified; fallback L | — |
| 3 | National League | 1 | 4 | 7,367 | done | nationalleague.ch API; EliteProspects and Benchrates for handedness | Verified; fallback L | — |
| 4 | SHL | 1 | 3 | 7,047 | done | Official SHL API; Slagskott when SHL omits handedness | Verified; fallback L | — |
| 5 | DEL | 2 | 8 | 7,563 | done | penny-del.org; EliteProspects when the official bio is incomplete | Verified; fallback L | — |
| 6 | Czech Extraliga | 2 | 7 | 5,740 | done | hokej.cz soupiska and stats; hokejovyzapis.cz game sheets | Verified; fallback L | — |
| 7 | Liiga | 2 | 6 | 4,636 | done | liiga.fi API | Verified; fallback L | — |
| 8 | ICE Hockey League | 2 | 9 | 3,164 | NEXT | eSports S3 JSON, `icehl.hokejovyzapis.cz`, competition 1; same format as DEL | Stick field, some null | Some null handedness; team colours |
| 9 | Slovak Extraliga | 2 | 11 | 2,435 | planned | HTML, hockeyslovakia.sk | Handedness present, with blanks | Site returns 403 to scripts; some handedness; colours |
| 10 | AHL | 2 | 5 | 5,863 | planned | HockeyTech lscluster feed, `client_code=ahl`, season 90 | Shoots field | Colours; logos are in the feed |
| 11 | HockeyAllsvenskan | 2 | 10 | 2,763 | planned | hockeyallsvenskan.se JSON (Statnet) | Shoots field | `/api/all-players` returns the current season only; need a 2025-26 roster snapshot |
| 12 | VHL | 2 | 13 | 1,754 | planned | vhlru.ru HTML | None in source | No handedness; colours; possible outreach |
| 13 | Swiss League | 2 | 15 | 1,611 | planned | SIHF API now restricted; public access refused | Unknown | No data source; candidate for manual roster entry or SIHF permission; possible outreach |
| 14 | EIHL | 3 | 14 | 3,815 | planned | eSports, `eihl.hokejovyzapis.cz`, competition 3 | Stick field | Colours |
| 15 | NCAA Division I | 3 | 16 | 3,513 | planned | ESPN API partial; rosters empty | Not in the partial API | Rosters must come from each school's athletics site; handedness; colours |
| 16 | Ligue Magnus | 3 | 17 | 2,744 | planned | liguemagnus.com admin-ajax JSON and HTML | Unverified | Handedness unverified; colours |
| 17 | EliteHockey Ligaen Norway | 3 | 19 | 2,114 | planned | HockeyLive Azure API | Unverified | Player routes and handedness unverified; colours |
| 18 | Metal Ligaen Denmark | 3 | 20 | 1,769 | planned | eSports, `den.hokejovyzapis.cz`, game-level only | Unverified | No season roster file; build from game sheets; colours |
| 19 | Polska Hokej Liga | 3 | 25 | 1,421 | planned | hokej.net HTML stats | None in source | No jersey numbers, handedness, or birth dates; colours; possible outreach |
| 20 | Asia League | 3 | 28 | 1,174 | planned | asiaicehockey.com HTML | None in source | No handedness; 2025-26 roster availability unverified; colours; possible outreach |
| 21 | U Sports | 3 | 21 | unknown | planned | PrestoSports HTML; site returns 403 | Unverified | Crowd figure; rosters; handedness; colours |
| 22 | Belarusian Extraleague | 3 | 22 | unknown | planned | extra.hockey.by HTML | Unverified | Crowd figure; handedness; season confirmation |
| 23 | Kazakhstan Pro Hokei Ligasy | 3 | 26 | unknown | planned | pro.ligasy.kz HTML | Present in source | Crowd figure; colours |
| 24 | ECHL | 3 | 12 | 5,018 | planned | HockeyTech, `client_code=echl`, season 73 | HockeyTech feed | Colours |
| 25 | DEL2 | 3 | 18 | 3,716 | planned | del-2.org HTML | Schusshand | Player pages return 403; colours |
| 26 | Maxa liga | 3 | 23 | 1,518 | planned | hokej.cz HTML | Stick field | Site shows 2026-27; need a 2025-26 snapshot |
| 27 | Mestis | 3 | 24 | 1,405 | planned | mestis.fi HTML | Some missing | No jersey numbers in the league list; some handedness |
| 28 | Alps Hockey League | 3 | — | 803 | planned | hockeydata.net; API key needed | Unknown | Data key; possible outreach |
| — | Slovakia 1. liga | 3 | — | — | not surveyed | Not yet surveyed | — | Division-2 survey |
| — | NCAA Division II and Division III | 4 | — | — | later | To be ranked later | — | Rank later |
| — | Canadian college, including ACAC | 4 | — | — | later | To be ranked later | — | One rung below U Sports; rank later |
| — | Remaining third-tier leagues | 4 | — | — | later | To be ranked later | — | Rank later |

## Prospect track

Roadmap Phase 6 roster pools, not playable leagues in this order:

- CHL: OHL, WHL, and QMJHL, HockeyTech.
- USHL: HockeyTech, season 88.

## Importer notes

- One eSports importer, extending the DEL importer, covers the ICE Hockey
  League, the EIHL, and Metal Ligaen.
- One HockeyTech importer covers the AHL, the ECHL, the CHL, and the USHL.
- Team colours are missing from almost every source. HockeyAllsvenskan is
  the exception.
- The EliteProspects API is a paid option for handedness gaps. It is not
  planned.

## Possible step: league outreach (not started)

For low-data leagues, a possible later step is contacting the league by
email or social media to explain the non-commercial fan project and ask
for roster data: jersey numbers, positions, and handedness. Ask for data
only, not brand or logo permission. No contact has been made. The
maintainer decides when.
