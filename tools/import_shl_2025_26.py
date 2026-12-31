#!/usr/bin/env python3
"""Import verified 2025-2026 SHL rosters and stats from public hockey APIs.

Primary source is the official SHL site API (season 2025/2026 regular-season
ssgt iuzqg7dqk9) plus that season's gameday boxscores. Handedness missing from
SHL is filled only when Slagskott matches the same name and birth date.
If handedness is still unavailable, the player is kept with Left (`L`) as a
tracked fallback for both skaters and goalies. Never invents player names,
jersey numbers, or stats.
"""

from __future__ import annotations

import argparse
import json
import sys
import time
import unicodedata
import urllib.error
import urllib.request
from collections import Counter, defaultdict
from pathlib import Path

SEASON_LABEL = "2025-2026"
SSGT_UUID = "iuzqg7dqk9"
SEASON_UUID = "xs4m9qupsi"
SERIES_UUID = "qQ9-bb0bzEWUk"
GAME_TYPE_UUID = "qQ9-af37Ti40B"
USER_AGENT = "NHL94WorldEdition/0.1 (noncommercial fan project)"

# Manual 2025-26 handedness verifications, keyed by SHL player uuid.
MANUAL_HANDEDNESS = {
    "qZi-dhQtfwf4": "L",  # Joey LaLeggia
    "g20iudc847": "L",  # Hugo Severgårdh
    "qUu-61uToOuI0": "R",  # August Tornberg
    "xv3ju66qwr": "L",  # Lukas Höglind
    "qZn-BWlb8Aoj": "R",  # Ty Rattie
    "w61he25vmr": "L",  # Axel Göransson
    "qRh-106C2swGD": "L",  # Maximilian Eisenmenger
    "fxqi9d8lf4": "L",  # Sean Malone
    "qQ9-dc463C7ze": "L",  # Martin Lundberg
    "qWb-2hh5U8tXH": "L",  # Carl Lidö
    "yvhsrt1l74": "L",  # Max Berglund
    "qWe-AgJC150kSr": "L",  # Elias Lindgren
}
SLAGSKOTT_LEAGUE_ID = 1

# 2025-26 identity from SHL layout-info, Swehockey contacts 18263, and
# regular-season home venues. HV71 is stored as HV7 because NHL '94 abbrevs
# are 2-3 characters. Örebro is ORE so the ROM encoder can keep an ASCII abbrev.
TEAMS = {
    "BIF": {
        "id": "brynas", "city": "Gävle", "name": "Brynäs IF", "abbrev": "BIF",
        "arena": "Monitor ERP Arena", "home": [0, 0, 0], "away": [255, 255, 255],
        "uuid": "1ab8-1ab8bfj7N",
    },
    "DIF": {
        "id": "djurgarden", "city": "Stockholm", "name": "Djurgårdens IF", "abbrev": "DIF",
        "arena": "Hovet", "home": [0, 51, 141], "away": [255, 204, 0],
        "uuid": "2459-2459QTs1f",
    },
    "FBK": {
        "id": "farjestad", "city": "Karlstad", "name": "Färjestad BK", "abbrev": "FBK",
        "arena": "Löfbergs Arena", "home": [0, 122, 51], "away": [255, 255, 255],
        "uuid": "752c-752c12zB7Z",
    },
    "FHC": {
        "id": "frolunda", "city": "Gothenburg", "name": "Frölunda HC", "abbrev": "FHC",
        "arena": "Scandinavium", "home": [200, 16, 46], "away": [255, 255, 255],
        "uuid": "087a-087aTQv9u",
    },
    "HV71": {
        "id": "hv71", "city": "Jönköping", "name": "HV71", "abbrev": "HV7",
        "arena": "Husqvarna Garden", "home": [0, 45, 114], "away": [255, 255, 255],
        "uuid": "3db0-3db09jXTE",
    },
    "LIF": {
        "id": "leksand", "city": "Leksand", "name": "Leksands IF", "abbrev": "LIF",
        "arena": "Tegera Arena", "home": [255, 255, 255], "away": [0, 61, 165],
        "uuid": "9541-95418PpkP",
    },
    "LHC": {
        "id": "linkoping", "city": "Linköping", "name": "Linköping HC", "abbrev": "LHC",
        "arena": "Saab Arena", "home": [0, 51, 153], "away": [255, 255, 255],
        "uuid": "41c4-41c4BiYZU",
    },
    "LHF": {
        "id": "lulea", "city": "Luleå", "name": "Luleå HF", "abbrev": "LHF",
        "arena": "Coop Norrbotten Arena", "home": [200, 16, 46], "away": [255, 210, 0],
        "uuid": "1a71-1a71gTHKh",
    },
    "MIF": {
        "id": "malmo", "city": "Malmö", "name": "Malmö Redhawks", "abbrev": "MIF",
        "arena": "Malmö Arena", "home": [0, 0, 0], "away": [255, 255, 255],
        "uuid": "8e6f-8e6fUXJvi",
    },
    "ORE": {
        "id": "orebro", "city": "Örebro", "name": "Örebro HK", "abbrev": "ORE",
        "arena": "Behrn Arena", "home": [200, 16, 46], "away": [255, 255, 255],
        "uuid": "82eb-82ebmgaJ8",
    },
    "RBK": {
        "id": "rogle", "city": "Ängelholm", "name": "Rögle BK", "abbrev": "RBK",
        "arena": "Catena Arena", "home": [0, 100, 60], "away": [255, 255, 255],
        "uuid": "ee93-ee93uy4oW",
    },
    "SKE": {
        "id": "skelleftea", "city": "Skellefteå", "name": "Skellefteå AIK", "abbrev": "SKE",
        "arena": "Skellefteå Kraft Arena", "home": [0, 0, 0], "away": [255, 210, 0],
        "uuid": "50e6-50e6DYeWM",
    },
    "TIK": {
        "id": "timra", "city": "Timrå", "name": "Timrå IK", "abbrev": "TIK",
        "arena": "SCA Arena", "home": [200, 16, 46], "away": [255, 255, 255],
        "uuid": "31d1-31d1NbSlR",
    },
    "VLH": {
        "id": "vaxjo", "city": "Växjö", "name": "Växjö Lakers", "abbrev": "VLH",
        "arena": "Vida Arena", "home": [0, 45, 98], "away": [255, 255, 255],
        "uuid": "fe02-fe02mf1FN",
    },
}

UUID_TO_CODE = {meta["uuid"]: code for code, meta in TEAMS.items()}
STAT_CODE_TO_CODE = {
    "BIF": "BIF", "DIF": "DIF", "FBK": "FBK", "FHC": "FHC", "HV71": "HV71",
    "LIF": "LIF", "LHC": "LHC", "LHF": "LHF", "MIF": "MIF", "ÖRE": "ORE",
    "ORE": "ORE", "OHK": "ORE", "RBK": "RBK", "SKE": "SKE", "SAIK": "SKE",
    "TIK": "TIK", "VLH": "VLH",
}


class JsonClient:
    def __init__(self, cache_dir: Path, pause_s: float = 0.04) -> None:
        self.cache_dir = cache_dir
        self.pause_s = pause_s
        self.cache_dir.mkdir(parents=True, exist_ok=True)

    def get(self, url: str) -> dict | list:
        key = url.replace("https://", "").replace("/", "_").replace("?", "_").replace("&", "_")
        path = self.cache_dir / f"{key}.json"
        if path.exists():
            return json.loads(path.read_text(encoding="utf-8"))
        req = urllib.request.Request(url, headers={"User-Agent": USER_AGENT, "Accept": "application/json"})
        last_error = None
        for attempt in range(4):
            try:
                with urllib.request.urlopen(req, timeout=40) as response:
                    payload = json.loads(response.read().decode("utf-8"))
                path.write_text(json.dumps(payload), encoding="utf-8")
                time.sleep(self.pause_s)
                return payload
            except (urllib.error.URLError, TimeoutError, json.JSONDecodeError) as exc:
                last_error = exc
                time.sleep(0.4 * (2 ** attempt))
        raise RuntimeError(f"failed to fetch {url}: {last_error}")


def normalize_name(value: str) -> str:
    text = unicodedata.normalize("NFKD", value or "")
    text = "".join(ch for ch in text if not unicodedata.combining(ch))
    return " ".join(text.casefold().split())


def kg_to_lbs(kg: int | float | None) -> int | None:
    if kg is None:
        return None
    return int(round(float(kg) * 2.2046226218))


def parse_save_pct(value) -> float:
    if value in (None, ""):
        return 0.0
    number = float(value)
    return number / 100.0 if number > 1.0 else number


def position_from_code(code: str, shoots: str) -> str | None:
    code = (code or "").upper()
    if code in ("GK", "G"):
        return "G"
    if code in ("LD", "RD", "LW", "RW", "C"):
        return code
    if code in ("CE",):
        return "C"
    if code in ("D",):
        if shoots == "R":
            return "RD"
        if shoots == "L":
            return "LD"
        return None
    if code in ("L",):
        return "LW"
    if code in ("R",):
        return "RW"
    return None


def most_common(values: list) -> object | None:
    filtered = [value for value in values if value not in (None, "", 0, "0")]
    if not filtered:
        return None
    return Counter(filtered).most_common(1)[0][0]


def verify_season(client: JsonClient) -> None:
    layout = client.get("https://www.shl.se/api/statistics-v2/layout-info")
    found = None
    for row in layout[0]["originalSeasonSeriesGameTypeTeams"]:
        if row.get("ssgtUuid") == SSGT_UUID:
            found = row
            break
    if not found:
        raise RuntimeError("2025/2026 SHL regular-season ssgt is missing")
    season = found.get("season") or {}
    series = found.get("series") or {}
    game_type = found.get("gameType") or {}
    if season.get("name") != "2025/2026" or series.get("code") != "SHL" or game_type.get("code") != "regular":
        raise RuntimeError(f"ssgt identity mismatch: {season} {series} {game_type}")
    teams = found.get("teams") or []
    if len(teams) != 14:
        raise RuntimeError(f"expected 14 SHL teams, got {len(teams)}")
    seen = {team["uuid"] for team in teams}
    missing = [code for code, meta in TEAMS.items() if meta["uuid"] not in seen]
    if missing:
        raise RuntimeError(f"layout missing teams: {missing}")


def load_stats_table(client: JsonClient, module: str) -> dict:
    payload = client.get(
        f"https://www.shl.se/api/statistics-v2/stats-info/{module}?count=1000&ssgtUuid={SSGT_UUID}"
    )
    table = payload[0]
    if int(table.get("totalCount") or 0) != len(table.get("stats") or []):
        raise RuntimeError(f"{module} stats truncated")
    return table


def slagskott_index(client: JsonClient) -> dict[tuple[str, str], dict]:
    listing = client.get(
        f"https://www.slagskott.se/api/players?leagueId={SLAGSKOTT_LEAGUE_ID}&limit=1000"
    )
    index: dict[tuple[str, str], dict] = {}
    for row in listing.get("data") or []:
        detail = client.get(f"https://www.slagskott.se/api/players/{row['id']}")
        player = detail.get("data") or {}
        birth = str(player.get("birthDate") or "")[:10]
        name = normalize_name(f"{player.get('firstName', '')} {player.get('lastName', '')}")
        if not name or not birth:
            continue
        stats = None
        for stat in player.get("playerStats") or []:
            league = stat.get("league") or {}
            if int(stat.get("leagueId") or 0) == SLAGSKOTT_LEAGUE_ID or league.get("season") == "2025/2026":
                stats = stat
                break
        index[(name, birth)] = {
            "shoots": str(player.get("shoots") or "").upper(),
            "weight_kg": player.get("weight"),
            "position": player.get("position"),
            "jersey": None if not stats else stats.get("jerseyNumber"),
            "id": player.get("id"),
        }
    return index


def collect_boxscores(client: JsonClient, isa_to_uuid: dict[int, str]) -> dict[str, dict]:
    schedule = client.get(
        "https://www.shl.se/api/sports-v2/game-schedule"
        f"?seasonUuid={SEASON_UUID}&seriesUuid={SERIES_UUID}&gameTypeUuid={GAME_TYPE_UUID}"
    )
    if schedule.get("ssgtUuid") != SSGT_UUID:
        raise RuntimeError(f"schedule ssgt mismatch: {schedule.get('ssgtUuid')}")
    evidence: dict[str, dict] = {}
    for game in schedule.get("gameInfo") or []:
        box = client.get(f"https://www.shl.se/api/gameday/player-stats/{game['uuid']}")
        sides = (
            ("homeTeamValue", game["homeTeamInfo"]["uuid"]),
            ("awayTeamValue", game["awayTeamInfo"]["uuid"]),
        )
        for side, team_uuid in sides:
            code = UUID_TO_CODE.get(team_uuid)
            if not code:
                raise RuntimeError(f"unknown team uuid {team_uuid}")
            names = {}
            for group in ("players", "goalkeepers"):
                block = (box.get(group) or {}).get(side) or {}
                if isinstance(block, dict):
                    names.update({str(pid): info for pid, info in block.items()})
            for group in ("stats", "gkStats"):
                for row in (box.get(group) or {}).get(side) or []:
                    isa = int((row.get("info") or {}).get("playerId") or 0)
                    uuid = isa_to_uuid.get(isa)
                    if not uuid:
                        continue
                    slot = evidence.setdefault(
                        uuid,
                        {
                            "teams": Counter(),
                            "jerseys": defaultdict(list),
                            "positions": defaultdict(list),
                            "skater": defaultdict(lambda: Counter()),
                            "goalie": defaultdict(lambda: Counter()),
                        },
                    )
                    slot["teams"][code] += 1
                    if row.get("NR") not in (None, ""):
                        slot["jerseys"][code].append(int(row["NR"]))
                    if row.get("POS"):
                        slot["positions"][code].append(str(row["POS"]))
                    if group == "stats":
                        stats = slot["skater"][code]
                        stats["games_played"] += 1
                        stats["goals"] += int(row.get("G") or 0)
                        stats["assists"] += int(row.get("A") or 0)
                        stats["points"] += int(row.get("TP") or 0)
                        stats["pim"] += int(row.get("PIM") or 0)
                        stats["shots"] += int(row.get("SOG") or 0)
                        stats["plus_minus"] += int(row.get("+/-") or 0)
                    else:
                        stats = slot["goalie"][code]
                        stats["games_played"] += 1
                        stats["goals_against"] += int(row.get("GA") or 0)
                        stats["saves"] += int(row.get("SVS") or 0)
                        stats["shots_against"] += int(row.get("SOGA") or 0)
                        if int(row.get("GA") or 0) == 0:
                            stats["shutouts"] += 1
    return evidence


def empty_stats() -> dict:
    return {
        "season": SEASON_LABEL,
        "games_played": 0,
        "goals": 0,
        "assists": 0,
        "points": 0,
        "plus_minus": 0,
        "pim": 0,
        "shots": 0,
        "wins": 0,
        "losses": 0,
        "shutouts": 0,
        "gaa": 0.0,
        "save_pct": 0.0,
    }


def build_player(row: dict, goalie: bool, evidence: dict, slagskott: dict, skipped: list[str],
                 unverified: list[dict]) -> dict | None:
    info = row["info"]
    uuid = info["uuid"]
    first = str(info.get("firstName") or "").strip()
    last = str(info.get("lastName") or "").strip()
    full_name = str(info.get("fullName") or f"{first} {last}").strip()
    if not full_name:
        skipped.append(f"{uuid}: missing official name")
        return None

    box = evidence.get(uuid)
    stats_code = STAT_CODE_TO_CODE.get(str((info.get("team") or {}).get("code") or info.get("teamCode") or ""))
    if box and box["teams"]:
        team_code = box["teams"].most_common(1)[0][0]
    else:
        team_code = stats_code
    if team_code not in TEAMS:
        skipped.append(f"{full_name}: no verified 2025-26 SHL team")
        return None

    shoots = str(info.get("shoots") or "").upper()
    slag = slagskott.get((normalize_name(full_name), str(info.get("birthDate") or "")[:10]))
    if shoots not in ("L", "R") and slag and slag.get("shoots") in ("L", "R"):
        shoots = slag["shoots"]
    if uuid in MANUAL_HANDEDNESS:
        shoots = MANUAL_HANDEDNESS[uuid]
    handedness_fallback = False
    if shoots not in ("L", "R"):
        shoots = "L"
        handedness_fallback = True

    jersey = None
    if box:
        jersey = most_common(box["jerseys"].get(team_code) or [])
    if jersey is None and info.get("number") not in (None, "", 0):
        jersey = int(info["number"])
    if jersey is None and slag and slag.get("jersey") not in (None, "", 0):
        jersey = int(slag["jersey"])
    if jersey is None:
        skipped.append(f"{TEAMS[team_code]['abbrev']} {full_name}: no verified 2025-26 jersey")
        return None

    pos_code = None
    if box:
        pos_code = most_common(box["positions"].get(team_code) or [])
    if not pos_code:
        pos_code = info.get("position")
    if not pos_code and slag:
        pos_code = slag.get("position")
    if goalie:
        pos_code = "GK"
    position = position_from_code(str(pos_code or ""), shoots)
    if not position:
        skipped.append(f"{TEAMS[team_code]['abbrev']} {full_name}: missing verified position")
        return None

    weight_kg = (info.get("weight") or {}).get("value")
    if weight_kg in (None, "", 0) and slag:
        weight_kg = slag.get("weight_kg")
    weight_lbs = kg_to_lbs(weight_kg) if weight_kg not in (None, "", 0) else None

    stats = empty_stats()
    multi_team = bool(box and len(box["teams"]) > 1)
    if goalie:
        if multi_team and box:
            g = box["goalie"][team_code]
            stats["games_played"] = int(g["games_played"])
            stats["shutouts"] = int(g["shutouts"])
            shots_against = int(g["shots_against"])
            saves = int(g["saves"])
            stats["save_pct"] = (saves / shots_against) if shots_against else 0.0
            stats["gaa"] = float(row.get("GAA") or 0.0)
        else:
            stats["games_played"] = int(row.get("GP") or 0)
            stats["wins"] = int(row.get("W") or 0)
            stats["losses"] = int(row.get("L") or 0)
            stats["shutouts"] = int(row.get("SO") or 0)
            stats["gaa"] = float(row.get("GAA") or 0.0)
            stats["save_pct"] = parse_save_pct(row.get("SVSPerc"))
    else:
        if multi_team and box:
            s = box["skater"][team_code]
            stats["games_played"] = int(s["games_played"])
            stats["goals"] = int(s["goals"])
            stats["assists"] = int(s["assists"])
            stats["points"] = int(s["points"])
            stats["plus_minus"] = int(s["plus_minus"])
            stats["pim"] = int(s["pim"])
            stats["shots"] = int(s["shots"])
        else:
            stats["games_played"] = int(row.get("GP") or 0)
            stats["goals"] = int(row.get("G") or 0)
            stats["assists"] = int(row.get("A") or 0)
            stats["points"] = int(row.get("TP") or 0)
            stats["plus_minus"] = int(row.get("PlusMinus") or 0)
            stats["pim"] = int(row.get("PIM") or 0)
            stats["shots"] = int(row.get("SOG") or 0)

    player = {
        "id": f"{TEAMS[team_code]['id']}-{uuid}",
        "shl_player_uuid": uuid,
        "full_name": full_name,
        "jersey_number": int(jersey),
        "position": position,
        "handedness": shoots,
        "stats": stats,
    }
    if weight_lbs:
        player["weight_lbs"] = weight_lbs
    if handedness_fallback:
        unverified.append(
            {
                "league": "SHL",
                "team": TEAMS[team_code]["abbrev"],
                "name": full_name,
                "jersey": int(jersey),
                "position": position,
                "needs": "handedness",
                "fallback": "L",
                "included": True,
            }
        )
    player["_team_code"] = team_code
    return player


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument(
        "--out",
        default=str(Path(__file__).resolve().parents[1] / "data" / "leagues" / "shl_2025_26.json"),
    )
    parser.add_argument("--cache-dir", default="/tmp/nhl94_shl_api_cache")
    args = parser.parse_args()

    client = JsonClient(Path(args.cache_dir))
    verify_season(client)

    skaters = load_stats_table(client, "players_summary")
    goalies = load_stats_table(client, "goalkeepers_summary")
    isa_to_uuid = {}
    for table in (skaters, goalies):
        for isa, player in (table.get("players") or {}).items():
            if player.get("uuid"):
                isa_to_uuid[int(isa)] = player["uuid"]

    print("fetching 2025-26 SHL boxscores...", file=sys.stderr)
    evidence = collect_boxscores(client, isa_to_uuid)
    print("fetching Slagskott handedness index...", file=sys.stderr)
    slagskott = slagskott_index(client)

    skipped: list[str] = []
    unverified: list[dict] = []
    by_team: dict[str, list[dict]] = {code: [] for code in TEAMS}
    goalie_uuids = {row["info"]["uuid"] for row in goalies["stats"]}
    for row in skaters["stats"]:
        info = row.get("info") or {}
        if info.get("uuid") in goalie_uuids:
            continue
        if str(info.get("position") or "").upper() in ("GK", "G"):
            continue
        built = build_player(row, False, evidence, slagskott, skipped, unverified)
        if built:
            by_team[built.pop("_team_code")].append(built)
    for row in goalies["stats"]:
        built = build_player(row, True, evidence, slagskott, skipped, unverified)
        if built:
            by_team[built.pop("_team_code")].append(built)

    teams = []
    for code, meta in TEAMS.items():
        players = by_team[code]
        players.sort(key=lambda p: (p["position"] != "G", p["full_name"], p["id"]))
        if not any(p["position"] == "G" for p in players):
            raise RuntimeError(f"{code} has no verified goalie")
        if len(players) < 6:
            raise RuntimeError(f"{code} has only {len(players)} verified players")
        if len(players) > 80:
            raise RuntimeError(f"{code} has {len(players)} players, over the JSON roster cap")
        teams.append(
            {
                "id": meta["id"],
                "league_id": "shl",
                "city": meta["city"],
                "name": meta["name"],
                "abbrev": meta["abbrev"],
                "arena": meta["arena"],
                "home_color": meta["home"],
                "away_color": meta["away"],
                "players": players,
            }
        )

    world = {
        "season": SEASON_LABEL,
        "comment": (
            "Official 2025-2026 SHL import. Names, stats, and boxscore jerseys come "
            "from www.shl.se. Missing handedness is filled only from Slagskott when "
            "name and birth date match. If handedness is still unavailable, the player "
            "is kept with Left (L) and listed in docs/UNVERIFIED_PLAYERS.md. "
            "Full season rosters are kept here; the NHL '94 encoder selects a "
            "match-ready 26-man subset."
        ),
        "source": {
            "layout": "https://www.shl.se/api/statistics-v2/layout-info",
            "skater_stats": (
                "https://www.shl.se/api/statistics-v2/stats-info/players_summary"
                f"?count=1000&ssgtUuid={SSGT_UUID}"
            ),
            "goalie_stats": (
                "https://www.shl.se/api/statistics-v2/stats-info/goalkeepers_summary"
                f"?count=1000&ssgtUuid={SSGT_UUID}"
            ),
            "boxscore": "https://www.shl.se/api/gameday/player-stats/<game_uuid>",
            "handedness_fallback": "https://www.slagskott.se/api/players/<id>",
            "team_contacts": "https://stats.swehockey.se/Teams/Info/Contacts/18263",
        },
        "leagues": [
            {
                "id": "shl",
                "name": "Swedish Hockey League",
                "short_name": "SHL",
                "country": "Sweden",
                "pyramid_id": "sweden",
                "tier": 1,
                "relegates_to": "hockeyallsvenskan",
                "rink_standard": "hybrid",
                "rules": {"notes": "2025-2026 SHL. Bottom club can relegate to HockeyAllsvenskan."},
                "teams": teams,
            }
        ],
    }
    out = Path(args.out)
    out.parent.mkdir(parents=True, exist_ok=True)
    out.write_text(json.dumps(world, indent=2, ensure_ascii=False) + "\n", encoding="utf-8")
    print(f"wrote {out} ({sum(len(t['players']) for t in teams)} players)", file=sys.stderr)
    if skipped:
        print("skipped players without verified identity fields:", file=sys.stderr)
        for line in skipped:
            print(f"  {line}", file=sys.stderr)
    if unverified:
        print("handedness fallbacks (Left L):", file=sys.stderr)
        for row in unverified:
            print(
                f"  {row['team']} {row['name']} #{row['jersey']} {row['position']}: "
                f"fallback {row['fallback']}",
                file=sys.stderr,
            )
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
