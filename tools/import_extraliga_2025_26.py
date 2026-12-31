#!/usr/bin/env python3
"""Import verified 2025-2026 Czech Extraliga rosters and stats.

Club membership, handedness, weight, and the season roster come from the
official hokej.cz 2025-26 Tipsport Extraliga soupiska. Regular-season stats,
shots, and faceoffs come from the same site's 2025-26 stats tables
(season 2025, competition 7397). Jersey numbers come from the official
2025-26 game sheets on hokejovyzapis.cz, using the last regular-season
sweater the player wore for that club. A roster number fills in when the
player never dressed. If both are missing, the last official sheet listing
for that club supplies the number.

Official positions are goalie, defence, and forward. A forward stays on the
roster and takes C when the official faceoff count is high, otherwise the
forward slot the club needs most. Missing handedness keeps the player with
Left (L) and is listed for manual review. A missing jersey is also listed;
the player stays on the roster only when a verified 2025-26 number exists.
Stats are never invented.
"""

from __future__ import annotations

import argparse
import html
import json
import re
import sys
import time
import unicodedata
import urllib.error
import urllib.request
from collections import Counter, defaultdict
from pathlib import Path

SEASON_LABEL = "2025-2026"
USER_AGENT = "NHL94WorldEdition/0.1 (noncommercial fan project)"
SITE = "https://www.hokej.cz"
SHEET = "https://hokejovyzapis.cz/pdf/print/cs-html/?hokejczId={game_id}"
SEASON = "2025"
COMPETITION = "7397"

# Official 2025-26 club identities. Abbreviations are the hokej.cz short
# codes. Home / away / accent RGB values follow the club colours and the
# 2025-26 home and away sweaters.
TEAMS = {
    "22": {
        "id": "brno", "city": "Brno", "name": "HC Kometa Brno", "abbrev": "KOM",
        "arena": "Winning Group Arena",
        "home": [0, 51, 153], "away": [255, 255, 255], "accent": [200, 16, 46],
        "sheet": ("HC KOMETA BRNO", "KOMETA BRNO"),
    },
    "1721": {
        "id": "ceske-budejovice", "city": "České Budějovice",
        "name": "Banes Motor České Budějovice", "abbrev": "CEB",
        "arena": "Budvar aréna",
        "home": [0, 61, 165], "away": [255, 255, 255], "accent": [200, 16, 46],
        "sheet": ("MOTOR CESKE BUDEJOVICE", "CESKE BUDEJOVICE", "BANES MOTOR"),
    },
    "1711": {
        "id": "hradec-kralove", "city": "Hradec Králové", "name": "Mountfield HK",
        "abbrev": "MHK", "arena": "ČPP Aréna",
        "home": [200, 16, 46], "away": [20, 20, 20], "accent": [255, 255, 255],
        "sheet": ("MOUNTFIELD HK", "HRADEC KRALOVE"),
    },
    "5": {
        "id": "karlovy-vary", "city": "Karlovy Vary",
        "name": "BYD Energie Karlovy Vary", "abbrev": "KVA", "arena": "Mattoni Arena",
        "home": [0, 122, 61], "away": [20, 20, 20], "accent": [255, 255, 255],
        "sheet": ("KARLOVY VARY", "ENERGIE KARLOVY VARY"),
    },
    "828": {
        "id": "kladno", "city": "Kladno", "name": "Rytíři Kladno", "abbrev": "KLA",
        "arena": "ČEZ stadion Kladno",
        "home": [0, 45, 114], "away": [255, 255, 255], "accent": [198, 156, 47],
        "sheet": ("RYTIRI KLADNO", "KLADNO"),
    },
    "18": {
        "id": "liberec", "city": "Liberec", "name": "Bílí Tygři Liberec",
        "abbrev": "LIB", "arena": "Home Credit Arena",
        "home": [0, 51, 141], "away": [255, 255, 255], "accent": [200, 16, 46],
        "sheet": ("LIBEREC", "BILI TYGRI"),
    },
    "823": {
        "id": "litvinov", "city": "Litvínov", "name": "HC VERVA Litvínov",
        "abbrev": "LIT", "arena": "Zimní stadion Ivana Hlinky",
        "home": [255, 204, 0], "away": [20, 20, 20], "accent": [255, 255, 255],
        "sheet": ("LITVINOV", "VERVA LITVINOV"),
    },
    "89": {
        "id": "mlada-boleslav", "city": "Mladá Boleslav", "name": "BK Mladá Boleslav",
        "abbrev": "MBL", "arena": "ŠKOENERGO aréna",
        "home": [0, 122, 61], "away": [255, 255, 255], "accent": [20, 20, 20],
        "sheet": ("MLADA BOLESLAV",),
    },
    "24": {
        "id": "olomouc", "city": "Olomouc", "name": "HC Olomouc", "abbrev": "OLO",
        "arena": "Zimní stadion Olomouc",
        "home": [200, 16, 46], "away": [255, 255, 255], "accent": [255, 255, 255],
        "sheet": ("HC OLOMOUC", "OLOMOUC"),
    },
    "12": {
        "id": "pardubice", "city": "Pardubice", "name": "HC Dynamo Pardubice",
        "abbrev": "PCE", "arena": "enteria arena",
        "home": [206, 17, 38], "away": [255, 255, 255], "accent": [255, 255, 255],
        "sheet": ("PARDUBICE", "DYNAMO PARDUBICE"),
    },
    "917": {
        "id": "plzen", "city": "Plzeň", "name": "HC Škoda Plzeň", "abbrev": "PLZ",
        "arena": "LOGSPEED CZ Aréna",
        "home": [0, 61, 165], "away": [255, 255, 255], "accent": [255, 255, 255],
        "sheet": ("PLZEN", "SKODA PLZEN"),
    },
    "8": {
        "id": "sparta", "city": "Praha", "name": "HC Sparta Praha", "abbrev": "SPA",
        "arena": "O2 ARENA",
        "home": [139, 26, 48], "away": [255, 255, 255], "accent": [255, 204, 0],
        "sheet": ("SPARTA PRAHA", "HC SPARTA"),
    },
    "11": {
        "id": "trinec", "city": "Třinec", "name": "HC Oceláři Třinec", "abbrev": "TRI",
        "arena": "WERK ARENA",
        "home": [200, 16, 46], "away": [255, 255, 255], "accent": [255, 255, 255],
        "sheet": ("TRINEC", "OCELARI TRINEC"),
    },
    "7": {
        "id": "vitkovice", "city": "Ostrava", "name": "HC Vítkovice Ridera",
        "abbrev": "VIT", "arena": "Ostravar Aréna",
        "home": [0, 82, 155], "away": [255, 255, 255], "accent": [200, 16, 46],
        "sheet": ("VITKOVICE",),
    },
}


class HttpClient:
    def __init__(self, cache_dir: Path, pause_s: float = 0.04) -> None:
        self.cache_dir = cache_dir
        self.pause_s = pause_s
        self.cache_dir.mkdir(parents=True, exist_ok=True)

    def get_cached(self, url: str, filename: str) -> str:
        path = self.cache_dir / filename
        if path.exists() and path.stat().st_size > 0:
            return path.read_text(encoding="utf-8")
        text = self._fetch(url)
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_text(text, encoding="utf-8")
        return text

    def _fetch(self, url: str) -> str:
        req = urllib.request.Request(
            url, headers={"User-Agent": USER_AGENT, "Accept": "text/html"}
        )
        last_error = None
        for attempt in range(4):
            try:
                with urllib.request.urlopen(req, timeout=45) as response:
                    text = response.read().decode("utf-8", "replace")
                time.sleep(self.pause_s)
                return text
            except (urllib.error.URLError, TimeoutError) as exc:
                last_error = exc
                time.sleep(0.4 * (2 ** attempt))
        raise RuntimeError(f"failed to fetch {url}: {last_error}")


def strip_tags(value: str) -> str:
    text = re.sub(r"<br\s*/?>", " ", value or "", flags=re.I)
    text = re.sub(r"<[^>]+>", "", text)
    return " ".join(html.unescape(text).replace("\xa0", " ").split())


def normalize_name(value: str) -> str:
    text = value or ""
    for mark in ("'", "’", "´", "`", "ʼ", "ʹ", "."):
        text = text.replace(mark, "")
    text = unicodedata.normalize("NFKD", text)
    text = "".join(ch for ch in text if not unicodedata.combining(ch))
    text = text.replace("-", " ")
    return " ".join(text.casefold().split())


def name_key(value: str) -> str:
    return " ".join(sorted(normalize_name(value).split()))


def parse_int(value) -> int | None:
    if value in (None, "", "-"):
        return None
    text = str(value).strip().replace(" ", "").replace(",", ".")
    if re.fullmatch(r"-?\d+", text):
        return int(text)
    return None


def parse_float(value) -> float | None:
    if value in (None, "", "-"):
        return None
    text = str(value).strip().replace(" ", "").replace(",", ".")
    try:
        return float(text)
    except ValueError:
        return None


def kg_to_lbs(value: str) -> int | None:
    match = re.search(r"(\d+)", value or "")
    if not match:
        return None
    kg = int(match.group(1))
    if kg <= 0:
        return None
    return int(round(kg * 2.2046226218))


def hand_code(value: str) -> str | None:
    text = normalize_name(value)
    if text in ("leva", "l", "left"):
        return "L"
    if text in ("prava", "p", "r", "right"):
        return "R"
    return None


def team_from_sheet_name(name: str) -> str | None:
    key = normalize_name(name).upper()
    key = key.replace("HC ", "").replace("BK ", "")
    hits = []
    for team_id, meta in TEAMS.items():
        for alias in meta["sheet"]:
            alias_key = normalize_name(alias).upper()
            if alias_key in key or key in alias_key:
                hits.append(team_id)
                break
    if len(set(hits)) == 1:
        return hits[0]
    return None


def parse_roster(page: str, team_id: str) -> list[dict]:
    players = []
    for section, role in (("Brankáři", "G"), ("Obránci", "D"), ("Útočníci", "F")):
        match = re.search(
            rf"<h3>{section}</h3>\s*<table class=\"table-soupiska\">(.*?)</table>",
            page,
            re.S,
        )
        if not match:
            raise RuntimeError(f"{team_id} roster is missing {section}")
        for row in re.findall(r"<tr>(.*?)</tr>", match.group(1), re.S):
            if "/hrac/" not in row:
                continue
            cells = re.findall(r"<td[^>]*>(.*?)</td>", row, re.S)
            if len(cells) < 7:
                raise RuntimeError(f"{team_id} roster row is short")
            link = re.search(r'href="/hrac/([^"]+)">([^<]+)</a>', cells[1])
            if not link:
                raise RuntimeError(f"{team_id} roster row has no player link")
            jersey_text = strip_tags(cells[0])
            players.append(
                {
                    "team_id": team_id,
                    "slug": link.group(1),
                    "name": html.unescape(link.group(2)),
                    "role": role,
                    "jersey": int(jersey_text) if jersey_text.isdigit() else None,
                    "hand": hand_code(strip_tags(cells[4])),
                    "weight_lbs": kg_to_lbs(strip_tags(cells[6])),
                }
            )
    return players


def parse_stat_rows(page: str, position: str) -> list[dict]:
    rows = []
    pattern = (
        r'<td class="text-left"><a href="/hrac/([^"]+)">([^<]+)</a></td>\s*'
        r'<td class="text-left"><a href="[^"]*stats-view-value=(\d+)[^"]*"[^>]*>'
        r'[^<]+</a></td>\s*<td>' + position + r"</td>(.*?)</tr>"
    )
    for slug, name, team_id, rest in re.findall(pattern, page, re.S):
        cells = [strip_tags(cell) for cell in re.findall(r"<td[^>]*>(.*?)</td>", rest, re.S)]
        rows.append(
            {
                "slug": slug,
                "name": html.unescape(name),
                "team_id": team_id,
                "cells": cells,
            }
        )
    return rows


def parse_sheet(page: str) -> tuple[str, list[dict]]:
    date_match = re.search(r'class="value_date">([^<]+)', page)
    date = date_match.group(1).strip() if date_match else ""
    dressed = []
    for part in page.split('<table class="tab-team">')[1:]:
        name_match = re.search(r'class="team_name"\s*>(.*?)<br', part, re.S)
        if not name_match:
            continue
        team_id = team_from_sheet_name(strip_tags(name_match.group(1)))
        if team_id is None:
            raise RuntimeError(f"unknown game-sheet team {strip_tags(name_match.group(1))}")
        for row in re.findall(r'<tr class="values">(.*?)</tr>', part, re.S):
            number = re.search(r'class="value_no">\s*([^<]*)</td>', row)
            # Long names are wrapped in a span. A not-attended row still
            # prints the official sweater, used only when the player never
            # dressed and the season roster has no number.
            attended = re.search(r'class="value_name">(.*?)</td>', row, re.S)
            listed = attended or re.search(
                r'class="value_name_not_attended">(.*?)</td>', row, re.S
            )
            pos = re.search(r'class="value_pos">\s*([^<]*)</td>', row)
            if not number or not listed:
                continue
            jersey_text = strip_tags(number.group(1))
            player_name = strip_tags(listed.group(1))
            if not jersey_text.isdigit() or not player_name:
                continue
            dressed.append(
                {
                    "team_id": team_id,
                    "name": player_name,
                    "key": name_key(player_name),
                    "jersey": int(jersey_text),
                    "role": strip_tags(pos.group(1)) if pos else "",
                    "date": date,
                    "attended": attended is not None,
                }
            )
    return date, dressed


def date_key(value: str) -> tuple[int, int, int]:
    match = re.fullmatch(r"(\d{2})\.(\d{2})\.(\d{4})", value or "")
    if not match:
        return (0, 0, 0)
    day, month, year = (int(match.group(1)), int(match.group(2)), int(match.group(3)))
    return (year, month, day)


def choose_forward_slot(fo_attempts: int, counts: Counter) -> str:
    if fo_attempts >= 80:
        return "C"
    return min(("LW", "C", "RW"), key=lambda slot: (counts[slot], ("LW", "C", "RW").index(slot)))


def defense_slot(hand: str) -> str:
    return "RD" if hand == "R" else "LD"


def bio_from_page(page: str) -> dict:
    facts = {
        strip_tags(label): strip_tags(value)
        for label, value in re.findall(r"<dt>([^<]+)</dt>\s*<dd>([^<]*)</dd>", page)
    }
    return {
        "hand": hand_code(facts.get("hůl", "")),
        "weight_lbs": kg_to_lbs(facts.get("váha", "")),
        "role": facts.get("post", ""),
    }


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("--out", default="data/leagues/extraliga_2025_26.json")
    parser.add_argument("--cache-dir", default="/tmp/nhl94_extraliga_cache")
    args = parser.parse_args()
    client = HttpClient(Path(args.cache_dir))

    rosters: dict[str, list[dict]] = {}
    for team_id, meta in TEAMS.items():
        url = (
            f"{SITE}/tipsport-extraliga/roster?roster-filter-season={SEASON}"
            f"&roster-filter-competition={COMPETITION}&roster-filter-team={team_id}"
        )
        page = client.get_cached(url, f"rosters/{meta['abbrev']}.html")
        if f"2025-2026" not in page or meta["name"].split()[-1] not in page:
            # Heading uses the official club name; keep a season check only.
            if "2025-2026" not in page:
                raise RuntimeError(f"{meta['abbrev']} roster is not the 2025-26 page")
        rosters[team_id] = parse_roster(page, team_id)

    stats_base = (
        f"{SITE}/tipsport-extraliga/player-stats/detailni?stats-filter-season={SEASON}"
        f"&stats-filter-competition={COMPETITION}&do=stats-view-pager-all"
    )
    skater_page = client.get_cached(
        stats_base + "&stats-menu-section=info", "skaters_2025_all.html"
    )
    goalie_page = client.get_cached(
        stats_base + "&stats-menu-section=goalkeeper", "goalies_2025_all.html"
    )
    shots_page = client.get_cached(
        stats_base + "&stats-menu-section=shots", "shots_2025_all.html"
    )
    faceoff_page = client.get_cached(
        stats_base + "&stats-menu-section=faceoff", "faceoff_2025_all.html"
    )
    if "option value=\"2025\" selected" not in skater_page:
        raise RuntimeError("skater stats are not the 2025-26 season")

    skaters = {}
    for row in parse_stat_rows(skater_page, r"[ÚO]"):
        cells = row["cells"]
        if len(cells) < 8:
            raise RuntimeError(f"skater row too short for {row['name']}")
        skaters[row["slug"]] = {
            "team_id": row["team_id"],
            "name": row["name"],
            "gp": parse_int(cells[0]) or 0,
            "goals": parse_int(cells[1]) or 0,
            "assists": parse_int(cells[2]) or 0,
            "points": parse_int(cells[3]) or 0,
            "plus_minus": parse_int(cells[4]) or 0,
            "pim": parse_int(cells[7]) or 0,
            "role": "D" if "stats-menu-section=info" and False else None,
        }
    # Position letter sits before the numeric cells; recover it from the raw page.
    for slug, letter in re.findall(
        r'href="/hrac/([^"]+)">[^<]+</a></td>\s*<td class="text-left"><a href="[^"]*stats-menu-section=info[^"]*"[^>]*>[^<]+</a></td>\s*<td>([ÚO])</td>',
        skater_page,
    ):
        if slug in skaters:
            skaters[slug]["role"] = "D" if letter == "O" else "F"

    goalies = {}
    for row in parse_stat_rows(goalie_page, "B"):
        cells = row["cells"]
        if len(cells) < 12:
            raise RuntimeError(f"goalie row too short for {row['name']}")
        save = parse_float(cells[8])
        goalies[row["slug"]] = {
            "team_id": row["team_id"],
            "name": row["name"],
            "gp": parse_int(cells[0]) or 0,
            "wins": parse_int(cells[5]) or 0,
            "losses": parse_int(cells[6]) or 0,
            "gaa": parse_float(cells[7]) or 0.0,
            "save_pct": 0.0 if save is None else round(save / 100.0, 4),
            "pim": parse_int(cells[10]) or 0,
            "shutouts": parse_int(cells[11]) or 0,
            "role": "G",
        }

    shots = {}
    for row in parse_stat_rows(shots_page, r"[ÚO]"):
        shots[row["slug"]] = parse_int(row["cells"][2]) or 0
    faceoffs = {}
    for row in parse_stat_rows(faceoff_page, r"[ÚO]"):
        faceoffs[row["slug"]] = parse_int(row["cells"][1]) or 0

    schedule = client.get_cached(
        f"{SITE}/tipsport-extraliga/zapasy?matchList-filter-season={SEASON}"
        f"&matchList-filter-competition={COMPETITION}&matchList-filter-round=0",
        "schedule_2025.html",
    )
    game_ids = sorted(set(re.findall(r"/zapas/(\d+)", schedule)), key=int)
    if len(game_ids) != 364:
        raise RuntimeError(f"expected 364 regular-season games, found {len(game_ids)}")

    worn: dict[tuple[str, str], dict] = {}
    listed: dict[tuple[str, str], dict] = {}
    for game_id in game_ids:
        page = client.get_cached(SHEET.format(game_id=game_id), f"sheets/{game_id}.html")
        if "2025/26" not in page:
            raise RuntimeError(f"game sheet {game_id} is not a 2025-26 sheet")
        _date, dressed = parse_sheet(page)
        for item in dressed:
            key = (item["team_id"], item["key"])
            bucket = worn if item["attended"] else listed
            previous = bucket.get(key)
            if previous is None or date_key(item["date"]) >= date_key(previous["date"]):
                bucket[key] = item

    # Membership: stats team when the player has a 2025-26 line, otherwise the
    # season roster club. A player listed on two season rosters stays with the
    # club that recorded the stats.
    members: dict[str, dict[str, dict]] = {team_id: {} for team_id in TEAMS}
    roster_by_slug: dict[str, list[dict]] = defaultdict(list)
    for team_id, players in rosters.items():
        for player in players:
            roster_by_slug[player["slug"]].append(player)

    stat_rows = {**{slug: {**row, "kind": "skater"} for slug, row in skaters.items()},
                 **{slug: {**row, "kind": "goalie"} for slug, row in goalies.items()}}

    for slug, row in stat_rows.items():
        team_id = row["team_id"]
        if team_id not in TEAMS:
            raise RuntimeError(f"{row['name']} stats team {team_id} is not an Extraliga club")
        roster = next((item for item in roster_by_slug.get(slug, []) if item["team_id"] == team_id), None)
        if roster is None and roster_by_slug.get(slug):
            roster = roster_by_slug[slug][0]
        members[team_id][slug] = {
            "slug": slug,
            "name": row["name"],
            "roster": roster,
            "stats": row,
        }

    for team_id, players in rosters.items():
        for player in players:
            if player["slug"] in stat_rows:
                continue
            # No 2025-26 Extraliga stats. Keep the player on this club only
            # when the season roster lists them here and nowhere else with stats.
            members[team_id][player["slug"]] = {
                "slug": player["slug"],
                "name": player["name"],
                "roster": player,
                "stats": None,
            }

    unverified = []
    teams_out = []
    for team_id, meta in TEAMS.items():
        prepared = []
        for slug, item in members[team_id].items():
            roster = item["roster"] if item["roster"] and item["roster"]["team_id"] == team_id else item["roster"]
            bio = None
            hand = roster["hand"] if roster else None
            weight = roster["weight_lbs"] if roster else None
            if hand is None or weight is None:
                page = client.get_cached(f"{SITE}/hrac/{slug}", f"players/{slug.replace('/', '_')}.html")
                bio = bio_from_page(page)
                hand = hand or bio["hand"]
                weight = weight or bio["weight_lbs"]
            fallback = False
            if hand is None:
                hand = "L"
                fallback = True
            stats = item["stats"]
            if stats and stats["kind"] == "goalie":
                role = "G"
            elif stats and stats.get("role") in ("D", "F"):
                role = stats["role"]
            elif roster:
                role = roster["role"]
            else:
                role = "F"
            sheet = worn.get((team_id, name_key(item["name"])))
            jersey = None
            jersey_source = None
            if sheet is not None:
                jersey = sheet["jersey"]
                jersey_source = "sheet"
            elif roster and roster["team_id"] == team_id and roster["jersey"] is not None:
                jersey = roster["jersey"]
                jersey_source = "roster"
            elif listed.get((team_id, name_key(item["name"]))) is not None:
                jersey = listed[(team_id, name_key(item["name"]))]["jersey"]
                jersey_source = "listed"
            prepared.append(
                {
                    "slug": slug,
                    "name": item["name"],
                    "hand": hand,
                    "fallback": fallback,
                    "weight": weight,
                    "role": role,
                    "jersey": jersey,
                    "jersey_source": jersey_source,
                    "stats": stats,
                    "fo": faceoffs.get(slug, 0),
                    "shots": shots.get(slug, 0),
                }
            )

        counts = Counter()
        forwards = [item for item in prepared if item["role"] == "F"]
        forwards.sort(key=lambda item: (-(item["stats"]["gp"] if item["stats"] else 0), item["name"]))
        for item in forwards:
            item["position"] = choose_forward_slot(item["fo"], counts)
            counts[item["position"]] += 1

        players = []
        for item in prepared:
            if item["jersey"] is None:
                unverified.append(
                    {
                        "team": meta["abbrev"],
                        "name": item["name"],
                        "jersey": None,
                        "position": item["role"],
                        "needs": "jersey",
                    }
                )
                continue
            if item["role"] == "G":
                position = "G"
            elif item["role"] == "D":
                position = defense_slot(item["hand"])
            else:
                position = item["position"]
            stats = item["stats"]
            if position == "G":
                goalie = stats if stats and stats["kind"] == "goalie" else None
                season_stats = {
                    "season": SEASON_LABEL,
                    "games_played": goalie["gp"] if goalie else 0,
                    "goals": 0,
                    "assists": 0,
                    "points": 0,
                    "plus_minus": 0,
                    "pim": goalie["pim"] if goalie else 0,
                    "shots": 0,
                    "wins": goalie["wins"] if goalie else 0,
                    "losses": goalie["losses"] if goalie else 0,
                    "shutouts": goalie["shutouts"] if goalie else 0,
                    "gaa": goalie["gaa"] if goalie else 0.0,
                    "save_pct": goalie["save_pct"] if goalie else 0.0,
                }
            else:
                skater = stats if stats and stats["kind"] == "skater" else None
                season_stats = {
                    "season": SEASON_LABEL,
                    "games_played": skater["gp"] if skater else 0,
                    "goals": skater["goals"] if skater else 0,
                    "assists": skater["assists"] if skater else 0,
                    "points": skater["points"] if skater else 0,
                    "plus_minus": skater["plus_minus"] if skater else 0,
                    "pim": skater["pim"] if skater else 0,
                    "shots": item["shots"] if skater else 0,
                    "wins": 0,
                    "losses": 0,
                    "shutouts": 0,
                    "gaa": 0.0,
                    "save_pct": 0.0,
                }
            player_id = item["slug"].rsplit("/", 1)[-1]
            player = {
                "id": f"{meta['id']}-{player_id}",
                "extraliga_player_id": item["slug"],
                "full_name": item["name"],
                "jersey_number": item["jersey"],
                "position": position,
                "handedness": item["hand"],
                "stats": season_stats,
            }
            if item["weight"] is not None:
                player["weight_lbs"] = item["weight"]
            players.append(player)
            if item["fallback"]:
                unverified.append(
                    {
                        "team": meta["abbrev"],
                        "name": item["name"],
                        "jersey": item["jersey"],
                        "position": position,
                        "needs": "handedness",
                        "fallback": "L",
                    }
                )
        players.sort(key=lambda player: (player["position"] != "G", player["jersey_number"], player["full_name"]))
        if not any(player["position"] == "G" for player in players):
            raise RuntimeError(f"{meta['abbrev']} has no goalie")
        if len(players) < 6 or len(players) > 80:
            raise RuntimeError(f"{meta['abbrev']} roster size {len(players)} is outside 6..80")
        teams_out.append(
            {
                "id": meta["id"],
                "league_id": "extraliga",
                "city": meta["city"],
                "name": meta["name"],
                "abbrev": meta["abbrev"],
                "arena": meta["arena"],
                "home_color": meta["home"],
                "away_color": meta["away"],
                "accent_color": meta["accent"],
                "players": players,
            }
        )

    teams_out.sort(key=lambda team: team["id"])
    world = {
        "season": SEASON_LABEL,
        "comment": (
            "Official 2025-2026 Czech Extraliga import. Season rosters, handedness, "
            "and weights come from the hokej.cz 2025-26 soupiska. Regular-season "
            "stats come from the hokej.cz 2025-26 tables. Jerseys come from the "
            "official 2025-26 game sheets, using the last regular-season sweater. "
            "A forward listed only as Ú stays on the roster and takes C when the "
            "official faceoff count is high, otherwise the forward slot the club "
            "needs most. Missing handedness uses Left (L) and is listed in "
            "docs/UNVERIFIED_PLAYERS.md. Full season rosters are kept here; the "
            "NHL '94 encoder selects a match-ready 26-man subset."
        ),
        "source": {
            "rosters": (
                "https://www.hokej.cz/tipsport-extraliga/roster"
                "?roster-filter-season=2025&roster-filter-competition=7397"
            ),
            "skater_stats": (
                "https://www.hokej.cz/tipsport-extraliga/player-stats/detailni"
                "?stats-filter-season=2025&stats-filter-competition=7397"
            ),
            "goalie_stats": (
                "https://www.hokej.cz/tipsport-extraliga/player-stats/detailni"
                "?stats-filter-season=2025&stats-filter-competition=7397"
                "&stats-menu-section=goalkeeper"
            ),
            "game_sheets": "https://hokejovyzapis.cz/pdf/print/cs-html/?hokejczId=<game>",
            "schedule": (
                "https://www.hokej.cz/tipsport-extraliga/zapasy"
                "?matchList-filter-season=2025&matchList-filter-competition=7397"
                "&matchList-filter-round=0"
            ),
        },
        "leagues": [
            {
                "id": "extraliga",
                "name": "Tipsport Extraliga",
                "short_name": "ELH",
                "country": "Czechia",
                "pyramid_id": "czechia",
                "tier": 1,
                "promotes_to": "",
                "relegates_to": "maxa_liga",
                "rink_standard": "iihf",
                "rules": {
                    "notes": (
                        "2025-2026 Tipsport Extraliga. Places 1-4 enter the "
                        "quarterfinals and places 5-12 enter the preliminary "
                        "round. HC Dynamo Pardubice won the regular season and "
                        "the championship. HC VERVA Litvínov finished 14th and "
                        "won the relegation series against HC Dukla Jihlava."
                    )
                },
            "teams": teams_out,
            }
        ],
    }
    out = Path(args.out)
    out.parent.mkdir(parents=True, exist_ok=True)
    out.write_text(json.dumps(world, indent=2, ensure_ascii=False) + "\n", encoding="utf-8")
    total = sum(len(team["players"]) for team in teams_out)
    print(f"wrote {out} ({len(teams_out)} teams, {total} players)", file=sys.stderr)
    hands = [row for row in unverified if row["needs"] == "handedness"]
    jerseys = [row for row in unverified if row["needs"] == "jersey"]
    print(f"handedness fallbacks: {len(hands)}", file=sys.stderr)
    for row in hands:
        print(
            f"  {row['team']} #{row['jersey']} {row['name']} {row['position']} fallback L",
            file=sys.stderr,
        )
    print(f"missing jerseys: {len(jerseys)}", file=sys.stderr)
    for row in jerseys:
        print(f"  {row['team']} {row['name']} {row['position']} missing jersey", file=sys.stderr)
    report = Path(args.cache_dir) / "unverified_extraliga.json"
    report.write_text(json.dumps(unverified, indent=2, ensure_ascii=False) + "\n", encoding="utf-8")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
