#!/usr/bin/env python3
"""Import verified 2025-2026 Liiga rosters and stats from the official Liiga API.

Season 2026 is the 2025-26 Liiga year. Rosters, handedness, weights, jerseys,
positions, and regular-season stats come from liiga.fi/api/v2. A season jersey
of 0 is treated as missing; the last 2025-26 regular-season game lineup is
used when that player dressed. Missing handedness keeps the player with Left
(`L`) and is listed for manual review. Jersey numbers and stats are never
invented. A player without a verified 2025-26 jersey is omitted.
"""

from __future__ import annotations

import argparse
import json
import sys
import time
import urllib.error
import urllib.request
from collections import Counter, defaultdict
from pathlib import Path

SEASON = 2026
SEASON_LABEL = "2025-2026"
USER_AGENT = "NHL94WorldEdition/0.1 (noncommercial fan project)"
API = "https://liiga.fi/api/v2"

# the maintainer's 2025-26 manual verifications.
MANUAL_HANDEDNESS = {
    32780178: "L",  # Matias Mäntykivi
    32755912: "R",  # Aaron Hakala
    40175887: "L",  # Sisu Heikkeri
    40190835: "L",  # Eetu Liukkonen
    40239519: "R",  # Aapo Katavisto
    32640153: "L",  # Jimi Suomi
    60954936: "L",  # Ludvig Larsson
}
MANUAL_JERSEY = {
    40058181: 16,  # Olli Eloranta, HPK
    40067247: 25,  # Topias Paganus, TPS
    40101864: 5,  # Topi Tikkanen, Ässät
    40202484: 9,  # Miska Helenius, Ässät
    40249129: 20,  # Luukas Koski, Ässät
    40209456: 34,  # Leevi Leppälahti, Ässät
}

# 2025-26 identity. Cities and arenas come from that season's official game
# rinks. Abbreviations are the official Liiga short names folded to ASCII and
# kept to 2-3 characters. Home/away RGB follows the club's 2025-26 kit where
# a season source names the sweater, otherwise the club colour boxes.
TEAMS = {
    "HIFK": {
        "id": "hifk", "city": "Helsinki", "name": "HIFK", "abbrev": "IFK",
        "home": [230, 30, 50], "away": [255, 255, 255],
    },
    "HPK": {
        "id": "hpk", "city": "Hämeenlinna", "name": "HPK", "abbrev": "HPK",
        "home": [236, 83, 2], "away": [255, 255, 255],
    },
    "Ilves": {
        "id": "ilves", "city": "Tampere", "name": "Ilves", "abbrev": "ILV",
        "home": [0, 105, 52], "away": [255, 203, 5],
    },
    "Jukurit": {
        "id": "jukurit", "city": "Mikkeli", "name": "Jukurit", "abbrev": "JUK",
        "home": [18, 94, 170], "away": [255, 255, 255],
    },
    "JYP": {
        "id": "jyp", "city": "Jyväskylä", "name": "JYP", "abbrev": "JYP",
        "home": [0, 0, 0], "away": [255, 255, 255],
    },
    "KalPa": {
        "id": "kalpa", "city": "Kuopio", "name": "KalPa", "abbrev": "KAL",
        "home": [255, 204, 0], "away": [0, 0, 0],
    },
    "K-Espoo": {
        "id": "kiekko-espoo", "city": "Espoo", "name": "Kiekko-Espoo", "abbrev": "KES",
        "home": [23, 47, 109], "away": [255, 255, 255],
    },
    "KooKoo": {
        "id": "kookoo", "city": "Kouvola", "name": "KooKoo", "abbrev": "KOO",
        "home": [0, 0, 0], "away": [255, 255, 255],
    },
    "Kärpät": {
        "id": "karpat", "city": "Oulu", "name": "Kärpät", "abbrev": "KAR",
        "home": [0, 0, 0], "away": [255, 255, 255],
    },
    "Lukko": {
        "id": "lukko", "city": "Rauma", "name": "Lukko", "abbrev": "LUK",
        "home": [1, 43, 115], "away": [255, 255, 255],
    },
    "Pelicans": {
        "id": "pelicans", "city": "Lahti", "name": "Pelicans", "abbrev": "PEL",
        "home": [0, 181, 226], "away": [255, 255, 255],
    },
    "SaiPa": {
        "id": "saipa", "city": "Lappeenranta", "name": "SaiPa", "abbrev": "SAI",
        "home": [254, 230, 0], "away": [0, 0, 0],
    },
    "Sport": {
        "id": "sport", "city": "Vaasa", "name": "Sport", "abbrev": "SPO",
        "home": [221, 34, 0], "away": [255, 255, 255],
    },
    "Tappara": {
        "id": "tappara", "city": "Tampere", "name": "Tappara", "abbrev": "TAP",
        "home": [12, 37, 119], "away": [255, 255, 255],
    },
    "TPS": {
        "id": "tps", "city": "Turku", "name": "TPS", "abbrev": "TPS",
        "home": [0, 0, 0], "away": [255, 255, 255],
    },
    "Ässät": {
        "id": "assat", "city": "Pori", "name": "Ässät", "abbrev": "ASS",
        "home": [216, 0, 11], "away": [255, 255, 255],
    },
}


class JsonClient:
    def __init__(self, cache_dir: Path, pause_s: float = 0.05) -> None:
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
                with urllib.request.urlopen(req, timeout=60) as response:
                    payload = json.loads(response.read().decode("utf-8"))
                path.write_text(json.dumps(payload), encoding="utf-8")
                time.sleep(self.pause_s)
                return payload
            except (urllib.error.URLError, TimeoutError, json.JSONDecodeError) as exc:
                last_error = exc
                time.sleep(0.4 * (2 ** attempt))
        raise RuntimeError(f"failed to fetch {url}: {last_error}")


def kg_to_lbs(kg) -> int | None:
    try:
        value = float(kg)
    except (TypeError, ValueError):
        return None
    if value <= 0:
        return None
    return int(round(value * 2.2046226218))


def parse_jersey(value) -> int | None:
    try:
        jersey = int(value)
    except (TypeError, ValueError):
        return None
    if 1 <= jersey <= 99:
        return jersey
    return None


def handedness_from_api(value: str) -> str | None:
    text = str(value or "").upper()
    if text in ("LEFT", "L"):
        return "L"
    if text in ("RIGHT", "R"):
        return "R"
    return None


def position_from_role(role: str, shoots: str) -> str | None:
    code = str(role or "").upper()
    if code in ("GOALIE", "MV", "G"):
        return "G"
    if code in ("CENTER", "KH", "C"):
        return "C"
    if code in ("LEFT_WING", "VL", "LW"):
        return "LW"
    if code in ("RIGHT_WING", "OL", "RW"):
        return "RW"
    if code in ("LEFT_DEFENSEMAN", "VP", "LD"):
        return "LD"
    if code in ("RIGHT_DEFENSEMAN", "OP", "RD"):
        return "RD"
    if code in ("DEFENSEMAN", "SEVENTH_DEFENSEMAN", "P", "D"):
        return "RD" if shoots == "R" else "LD"
    return None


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


def verify_standings(client: JsonClient) -> None:
    data = client.get(f"{API}/standings?season={SEASON}")
    rows = data.get("season") or []
    names = {row.get("teamName") for row in rows}
    if names != set(TEAMS):
        raise RuntimeError(f"2025-26 Liiga standings teams mismatch: {sorted(names)}")
    for row in rows:
        if int(row.get("games") or 0) != 60:
            raise RuntimeError(f"{row.get('teamName')} regular-season games != 60")


def arenas_from_games(client: JsonClient) -> dict[str, str]:
    games = client.get(f"{API}/games?tournament=runkosarja&season={SEASON}")
    if not isinstance(games, list) or len(games) != 480:
        raise RuntimeError(f"expected 480 regular-season games, got {0 if not isinstance(games, list) else len(games)}")
    counts: dict[str, Counter] = defaultdict(Counter)
    for game in games:
        if int(game.get("season") or 0) != SEASON:
            raise RuntimeError("regular-season game is not season 2026")
        home = (game.get("homeTeam") or {}).get("teamName")
        rink = ((game.get("iceRink") or {}).get("name") or "").strip()
        if home in TEAMS and rink:
            counts[home][rink] += 1
    arenas = {}
    for team in TEAMS:
        if not counts[team]:
            raise RuntimeError(f"{team} has no verified 2025-26 home rink")
        arenas[team] = counts[team].most_common(1)[0][0]
    return arenas


def last_regular_jersey(client: JsonClient, player_id: int, team_name: str) -> int | None:
    log = client.get(f"{API}/players/info/{player_id}/games/{SEASON}")
    games = list(log.get("regular") or [])
    games.sort(key=lambda row: str(row.get("date") or ""))
    for game in reversed(games):
        game_id = game.get("gameId")
        if game_id is None:
            continue
        detail = client.get(f"{API}/games/{SEASON}/{game_id}")
        for side in ("homeTeamPlayers", "awayTeamPlayers"):
            for row in detail.get(side) or []:
                if int(row.get("id") or 0) != player_id:
                    continue
                if row.get("teamName") and row.get("teamName") != team_name:
                    continue
                jersey = parse_jersey(row.get("jersey"))
                if jersey is not None:
                    return jersey
    return None


def build_stats(row: dict, goalie: bool) -> dict:
    stats = empty_stats()
    if row.get("playedGames") is not None:
        stats["games_played"] = int(row.get("playedGames") or 0)
    else:
        stats["games_played"] = int(row.get("games") or 0)
    stats["pim"] = int(row.get("penaltyMinutes") or 0)
    if goalie:
        stats["wins"] = int(row.get("gkWins") or 0)
        stats["losses"] = int(row.get("gkLosses") or 0)
        stats["shutouts"] = int(row.get("shutOut") or 0)
        if row.get("goalsAgainstAvg") is not None:
            stats["gaa"] = round(float(row.get("goalsAgainstAvg") or 0.0), 2)
        if row.get("savePercentage") is not None:
            stats["save_pct"] = round(float(row.get("savePercentage") or 0.0) / 100.0, 4)
        stats["goals"] = int(row.get("goals") or 0)
        stats["assists"] = int(row.get("assists") or 0)
        stats["points"] = int(row.get("points") or 0)
    else:
        stats["goals"] = int(row.get("goals") or 0)
        stats["assists"] = int(row.get("assists") or 0)
        stats["points"] = int(row.get("points") or 0)
        stats["plus_minus"] = int(row.get("plusMinus") or 0)
        stats["shots"] = int(row.get("shots") or 0)
    return stats


def build_player(client: JsonClient, info: dict, stats: dict, skipped: list[str],
                 unverified: list[dict]) -> dict | None:
    team_name = stats.get("teamName") or info.get("teamName")
    meta = TEAMS.get(team_name)
    player_id = int(stats.get("playerId") or info.get("id"))
    first = str(info.get("firstName") or stats.get("firstName") or "").strip()
    last = str(info.get("lastName") or stats.get("lastName") or "").strip()
    full_name = f"{first} {last}".strip()
    if not meta or not full_name:
        skipped.append(f"{player_id}: missing verified 2025-26 team or name")
        return None

    shoots = handedness_from_api(info.get("handedness"))
    if player_id in MANUAL_HANDEDNESS:
        shoots = MANUAL_HANDEDNESS[player_id]
    handedness_fallback = False
    if shoots is None:
        shoots = "L"
        handedness_fallback = True

    role = info.get("role") or stats.get("role")
    if stats.get("goalkeeper"):
        role = "GOALIE"
    position = position_from_role(str(role or ""), shoots)
    if position is None:
        skipped.append(f"{team_name} {full_name}: no verified specific position")
        unverified.append(
            {
                "league": "Liiga",
                "team": meta["abbrev"],
                "name": full_name,
                "jersey": parse_jersey(info.get("jersey")) or parse_jersey(stats.get("jersey")),
                "position": str(role or "unknown"),
                "needs": "position",
                "fallback": None,
                "included": False,
            }
        )
        return None

    jersey = parse_jersey(stats.get("jersey")) or parse_jersey(info.get("jersey"))
    if jersey is None and int(stats.get("games") or 0) > 0:
        jersey = last_regular_jersey(client, player_id, team_name)
    if jersey is None and player_id in MANUAL_JERSEY:
        jersey = MANUAL_JERSEY[player_id]
    if jersey is None:
        skipped.append(f"{team_name} {full_name}: no verified 2025-26 jersey")
        unverified.append(
            {
                "league": "Liiga",
                "team": meta["abbrev"],
                "name": full_name,
                "jersey": None,
                "position": position,
                "needs": "jersey",
                "fallback": None,
                "included": False,
            }
        )
        return None

    player = {
        "id": f"{meta['id']}-{player_id}",
        "liiga_player_id": player_id,
        "full_name": full_name,
        "jersey_number": jersey,
        "position": position,
        "handedness": shoots,
        "stats": build_stats(stats, position == "G"),
    }
    weight = kg_to_lbs(info.get("weight"))
    if weight is not None:
        player["weight_lbs"] = weight
    if handedness_fallback:
        unverified.append(
            {
                "league": "Liiga",
                "team": meta["abbrev"],
                "name": full_name,
                "jersey": jersey,
                "position": position,
                "needs": "handedness",
                "fallback": "L",
                "included": True,
            }
        )
    player["_team"] = team_name
    return player


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument(
        "--out",
        default=str(Path(__file__).resolve().parents[1] / "data" / "leagues" / "liiga_2025_26.json"),
    )
    parser.add_argument("--cache-dir", default="/tmp/nhl94_liiga_api_cache")
    args = parser.parse_args()

    client = JsonClient(Path(args.cache_dir))
    verify_standings(client)
    arenas = arenas_from_games(client)

    info_rows = client.get(
        f"{API}/players/info?fromSeason={SEASON}&toSeason={SEASON}&tournament=runkosarja"
    )
    skaters = client.get(
        f"{API}/players/stats/summed/{SEASON}/{SEASON}/runkosarja/true?dataType=basicStats"
    )
    goalies = client.get(
        f"{API}/players/stats/summed/{SEASON}/{SEASON}/runkosarja/true?dataType=basicStatsGk"
    )
    if not isinstance(info_rows, list) or not isinstance(skaters, list) or not isinstance(goalies, list):
        raise RuntimeError("unexpected Liiga API payload")

    info_index = {(int(row["id"]), row.get("teamName")): row for row in info_rows}
    skipped: list[str] = []
    unverified: list[dict] = []
    by_team: dict[str, list[dict]] = {name: [] for name in TEAMS}

    for stats in list(skaters) + list(goalies):
        player_id = int(stats["playerId"])
        team_name = stats.get("teamName")
        info = info_index.get((player_id, team_name))
        if info is None:
            skipped.append(f"{team_name} {player_id}: no matching 2025-26 bio row")
            continue
        built = build_player(client, info, stats, skipped, unverified)
        if built:
            by_team[built.pop("_team")].append(built)

    teams = []
    for team_name, meta in TEAMS.items():
        players = by_team[team_name]
        players.sort(key=lambda p: (p["position"] != "G", p["full_name"], p["id"]))
        if not any(p["position"] == "G" for p in players):
            raise RuntimeError(f"{meta['abbrev']} has no verified goalie")
        if len(players) < 6:
            raise RuntimeError(f"{meta['abbrev']} has only {len(players)} verified players")
        if len(players) > 80:
            raise RuntimeError(f"{meta['abbrev']} has {len(players)} players, over the JSON roster cap")
        teams.append(
            {
                "id": meta["id"],
                "league_id": "liiga",
                "city": meta["city"],
                "name": meta["name"],
                "abbrev": meta["abbrev"],
                "arena": arenas[team_name],
                "home_color": meta["home"],
                "away_color": meta["away"],
                "players": players,
            }
        )
    teams.sort(key=lambda team: team["id"])

    world = {
        "season": SEASON_LABEL,
        "comment": (
            "Official 2025-2026 Liiga import. Rosters, jerseys, positions, handedness, "
            "weights, and regular-season stats come from liiga.fi/api/v2 season 2026. "
            "A season jersey of 0 is replaced by the last 2025-26 regular-season game "
            "sweater when the player dressed. Missing handedness uses Left (L) and is "
            "listed in docs/UNVERIFIED_PLAYERS.md. Full season rosters are kept here; "
            "the NHL '94 encoder selects a match-ready 26-man subset."
        ),
        "source": {
            "standings": f"{API}/standings?season={SEASON}",
            "games": f"{API}/games?tournament=runkosarja&season={SEASON}",
            "players": (
                f"{API}/players/info?fromSeason={SEASON}&toSeason={SEASON}&tournament=runkosarja"
            ),
            "skater_stats": (
                f"{API}/players/stats/summed/{SEASON}/{SEASON}/runkosarja/true?dataType=basicStats"
            ),
            "goalie_stats": (
                f"{API}/players/stats/summed/{SEASON}/{SEASON}/runkosarja/true?dataType=basicStatsGk"
            ),
            "game": f"{API}/games/{SEASON}/<gameId>",
        },
        "leagues": [
            {
                "id": "liiga",
                "name": "Liiga",
                "short_name": "Liiga",
                "country": "Finland",
                "pyramid_id": "finland",
                "tier": 1,
                "relegates_to": "mestis",
                "rink_standard": "iihf",
                "rules": {
                    "notes": "2025-2026 Liiga. Bottom club can enter the Mestis relegation series."
                },
                "teams": teams,
            }
        ],
    }
    out = Path(args.out)
    out.parent.mkdir(parents=True, exist_ok=True)
    out.write_text(json.dumps(world, indent=2, ensure_ascii=False) + "\n", encoding="utf-8")
    total = sum(len(team["players"]) for team in teams)
    print(f"wrote {out} ({total} players)", file=sys.stderr)
    if skipped:
        print("skipped players:", file=sys.stderr)
        for line in skipped:
            print(f"  {line}", file=sys.stderr)
    fallbacks = [row for row in unverified if row.get("included")]
    omitted = [row for row in unverified if not row.get("included")]
    if fallbacks:
        print("handedness fallbacks (Left L):", file=sys.stderr)
        for row in fallbacks:
            print(
                f"  {row['team']} {row['name']} #{row['jersey']} {row['position']}",
                file=sys.stderr,
            )
    if omitted:
        print("omitted unverified players:", file=sys.stderr)
        for row in omitted:
            print(
                f"  {row['team']} {row['name']} {row['position']}: needs {row['needs']}",
                file=sys.stderr,
            )
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
