#!/usr/bin/env python3
"""Import verified 2025-2026 NHL rosters and stats from the official NHL API.

Never invents player names, jersey numbers, or stats. The
`/roster/<TEAM>/20252026` snapshot is incomplete and can carry later sweater
numbers, so anyone who dressed in 2025-26 takes the jersey from that club's
official boxscore. Players whose jersey cannot be verified are omitted and
reported. Missing handedness uses Left (`L`) as a tracked fallback for both
skaters and goalies.
"""

from __future__ import annotations

import argparse
import json
import sys
import time
import urllib.error
import urllib.request
from pathlib import Path

SEASON = "20252026"
SEASON_LABEL = "2025-2026"
STANDINGS_DATE = "2026-04-16"
USER_AGENT = "NHL94WorldEdition/0.1 (noncommercial fan project)"

# Manual 2025-26 verifications. These survive a refresh when the season
# roster snapshot still has an empty sweater or empty shootsCatches.
MANUAL_JERSEY = {
    8484238: 24,  # Anton Wahlberg, ANA
    8483763: 79,  # Maksymilian Szuber, MTL
    8481019: 13,  # David Gustafsson, PIT
}
MANUAL_HANDEDNESS = {
    8486169: "L",  # Jake Livanavage, PIT
}

# 2025-26 identity, arenas, and home/away jersey RGB. Utah is the Mammoth.
# Home is the primary colour sweater; away is the white (or club away) sweater.
TEAMS = {
    "ANA": {"city": "Anaheim", "name": "Ducks", "arena": "Honda Center",
            "home": [207, 69, 32], "away": [255, 255, 255]},
    "BOS": {"city": "Boston", "name": "Bruins", "arena": "TD Garden",
            "home": [0, 0, 0], "away": [255, 255, 255]},
    "BUF": {"city": "Buffalo", "name": "Sabres", "arena": "KeyBank Center",
            "home": [0, 48, 135], "away": [255, 255, 255]},
    "CGY": {"city": "Calgary", "name": "Flames", "arena": "Scotiabank Saddledome",
            "home": [210, 0, 28], "away": [255, 255, 255]},
    "CAR": {"city": "Carolina", "name": "Hurricanes", "arena": "Lenovo Center",
            "home": [206, 17, 38], "away": [255, 255, 255]},
    "CHI": {"city": "Chicago", "name": "Blackhawks", "arena": "United Center",
            "home": [207, 10, 44], "away": [255, 255, 255]},
    "COL": {"city": "Colorado", "name": "Avalanche", "arena": "Ball Arena",
            "home": [111, 38, 61], "away": [255, 255, 255]},
    "CBJ": {"city": "Columbus", "name": "Blue Jackets", "arena": "Nationwide Arena",
            "home": [0, 38, 84], "away": [255, 255, 255]},
    "DAL": {"city": "Dallas", "name": "Stars", "arena": "American Airlines Center",
            "home": [0, 104, 71], "away": [255, 255, 255]},
    "DET": {"city": "Detroit", "name": "Red Wings", "arena": "Little Caesars Arena",
            "home": [206, 17, 38], "away": [255, 255, 255]},
    "EDM": {"city": "Edmonton", "name": "Oilers", "arena": "Rogers Place",
            "home": [0, 32, 91], "away": [255, 255, 255]},
    "FLA": {"city": "Florida", "name": "Panthers", "arena": "Amerant Bank Arena",
            "home": [200, 16, 46], "away": [255, 255, 255]},
    "LAK": {"city": "Los Angeles", "name": "Kings", "arena": "Crypto.com Arena",
            "home": [17, 17, 17], "away": [255, 255, 255]},
    "MIN": {"city": "Minnesota", "name": "Wild", "arena": "Grand Casino Arena",
            "home": [21, 71, 52], "away": [255, 255, 255]},
    "MTL": {"city": "Montreal", "name": "Canadiens", "arena": "Bell Centre",
            "home": [175, 30, 45], "away": [255, 255, 255]},
    "NSH": {"city": "Nashville", "name": "Predators", "arena": "Bridgestone Arena",
            "home": [255, 184, 28], "away": [255, 255, 255]},
    "NJD": {"city": "New Jersey", "name": "Devils", "arena": "Prudential Center",
            "home": [206, 17, 38], "away": [255, 255, 255]},
    "NYI": {"city": "New York", "name": "Islanders", "arena": "UBS Arena",
            "home": [0, 83, 155], "away": [255, 255, 255]},
    "NYR": {"city": "New York", "name": "Rangers", "arena": "Madison Square Garden",
            "home": [0, 56, 168], "away": [255, 255, 255]},
    "OTT": {"city": "Ottawa", "name": "Senators", "arena": "Canadian Tire Centre",
            "home": [0, 0, 0], "away": [255, 255, 255]},
    "PHI": {"city": "Philadelphia", "name": "Flyers", "arena": "Xfinity Mobile Arena",
            "home": [247, 73, 2], "away": [255, 255, 255]},
    "PIT": {"city": "Pittsburgh", "name": "Penguins", "arena": "PPG Paints Arena",
            "home": [0, 0, 0], "away": [255, 255, 255]},
    "SJS": {"city": "San Jose", "name": "Sharks", "arena": "SAP Center",
            "home": [0, 109, 117], "away": [255, 255, 255]},
    "SEA": {"city": "Seattle", "name": "Kraken", "arena": "Climate Pledge Arena",
            "home": [0, 22, 40], "away": [255, 255, 255]},
    "STL": {"city": "St. Louis", "name": "Blues", "arena": "Enterprise Center",
            "home": [0, 47, 135], "away": [255, 255, 255]},
    "TBL": {"city": "Tampa Bay", "name": "Lightning", "arena": "Benchmark International Arena",
            "home": [0, 40, 104], "away": [255, 255, 255]},
    "TOR": {"city": "Toronto", "name": "Maple Leafs", "arena": "Scotiabank Arena",
            "home": [0, 32, 91], "away": [255, 255, 255]},
    "UTA": {"city": "Utah", "name": "Mammoth", "arena": "Delta Center",
            "home": [0, 0, 0], "away": [255, 255, 255]},
    "VAN": {"city": "Vancouver", "name": "Canucks", "arena": "Rogers Arena",
            "home": [0, 32, 91], "away": [255, 255, 255]},
    "VGK": {"city": "Vegas", "name": "Golden Knights", "arena": "T-Mobile Arena",
            "home": [51, 63, 66], "away": [255, 255, 255]},
    "WSH": {"city": "Washington", "name": "Capitals", "arena": "Capital One Arena",
            "home": [200, 16, 46], "away": [255, 255, 255]},
    "WPG": {"city": "Winnipeg", "name": "Jets", "arena": "Canada Life Centre",
            "home": [4, 30, 66], "away": [255, 255, 255]},
}


class NhlClient:
    def __init__(self, cache_dir: Path, pause_s: float = 0.05) -> None:
        self.cache_dir = cache_dir
        self.pause_s = pause_s
        self.cache_dir.mkdir(parents=True, exist_ok=True)

    def get(self, url: str) -> dict | list:
        key = url.replace("https://", "").replace("/", "_")
        path = self.cache_dir / f"{key}.json"
        if path.exists():
            return json.loads(path.read_text(encoding="utf-8"))
        req = urllib.request.Request(url, headers={"User-Agent": USER_AGENT})
        last_error = None
        for attempt in range(4):
            try:
                with urllib.request.urlopen(req, timeout=30) as response:
                    payload = json.loads(response.read().decode("utf-8"))
                path.write_text(json.dumps(payload), encoding="utf-8")
                time.sleep(self.pause_s)
                return payload
            except (urllib.error.URLError, TimeoutError, json.JSONDecodeError) as exc:
                last_error = exc
                time.sleep(0.4 * (2 ** attempt))
        raise RuntimeError(f"failed to fetch {url}: {last_error}")


def localized(value) -> str:
    if isinstance(value, dict):
        return str(value.get("default") or "").strip()
    return str(value or "").strip()


def position_from_api(code: str, shoots: str) -> str:
    code = (code or "").upper()
    if code == "G":
        return "G"
    if code in ("L", "LW"):
        return "LW"
    if code in ("R", "RW"):
        return "RW"
    if code in ("C",):
        return "C"
    if code in ("D", "LD", "RD"):
        return "RD" if (shoots or "").upper() == "R" else "LD"
    raise ValueError(f"unknown position code {code!r}")


def handedness_from_api(value: str) -> str:
    text = (value or "").upper()
    if text in ("L", "LEFT"):
        return "L"
    if text in ("R", "RIGHT"):
        return "R"
    raise ValueError(f"unknown handedness {value!r}")


def verify_standings(client: NhlClient) -> None:
    data = client.get(f"https://api-web.nhle.com/v1/standings/{STANDINGS_DATE}")
    rows = data.get("standings") or []
    if len(rows) != 32:
        raise RuntimeError(f"expected 32 standing teams, got {len(rows)}")
    seen = {}
    for row in rows:
        abbrev = localized(row.get("teamAbbrev"))
        seen[abbrev] = {
            "city": localized(row.get("placeName")),
            "name": localized(row.get("teamCommonName")),
            "full": localized(row.get("teamName")),
        }
    missing = [abbrev for abbrev in TEAMS if abbrev not in seen]
    if missing:
        raise RuntimeError(f"standings missing teams: {missing}")
    utah = seen["UTA"]
    if utah["name"] != "Mammoth" or utah["full"] != "Utah Mammoth":
        raise RuntimeError(f"Utah 2025-26 identity mismatch: {utah}")
    for abbrev, meta in TEAMS.items():
        official = seen[abbrev]
        if official["name"] != meta["name"]:
            raise RuntimeError(
                f"{abbrev} nickname mismatch: API {official['name']!r} vs table {meta['name']!r}"
            )


def roster_index(roster: dict) -> dict[int, dict]:
    out = {}
    for group in ("forwards", "defensemen", "goalies"):
        for player in roster.get(group) or []:
            out[int(player["id"])] = player
    return out


def stats_index(club_stats: dict) -> dict[int, dict]:
    out = {}
    for player in club_stats.get("skaters") or []:
        row = dict(player)
        row["_goalie"] = False
        out[int(player["playerId"])] = row
    for player in club_stats.get("goalies") or []:
        row = dict(player)
        row["_goalie"] = True
        out[int(player["playerId"])] = row
    return out


def nhl_teams_played(client: NhlClient, player_id: int) -> set[str]:
    log = client.get(f"https://api-web.nhle.com/v1/player/{player_id}/game-log/{SEASON}/2")
    return {str(game.get("teamAbbrev")) for game in (log.get("gameLog") or []) if game.get("teamAbbrev")}


def jersey_from_boxscore(client: NhlClient, player_id: int, team: str) -> int | None:
    log = client.get(f"https://api-web.nhle.com/v1/player/{player_id}/game-log/{SEASON}/2")
    games = [g for g in (log.get("gameLog") or []) if g.get("teamAbbrev") == team]
    # Last regular-season appearance is the season sweater if a player changed
    # numbers; the roster snapshot can already show a later club's number.
    for game in reversed(games[-3:]):
        box = client.get(f"https://api-web.nhle.com/v1/gamecenter/{game['gameId']}/boxscore")
        stats = box.get("playerByGameStats") or {}
        for side in ("homeTeam", "awayTeam"):
            block = stats.get(side) or {}
            for group in ("forwards", "defense", "goalies"):
                for row in block.get(group) or []:
                    if int(row.get("playerId") or 0) == player_id and "sweaterNumber" in row:
                        return int(row["sweaterNumber"])
    return None


def landing_bio(client: NhlClient, player_id: int) -> dict:
    return client.get(f"https://api-web.nhle.com/v1/player/{player_id}/landing")


def build_player(client: NhlClient, team: str, player_id: int, roster_row: dict | None,
                 stats_row: dict | None, skipped: list[str],
                 unverified: list[dict]) -> dict | None:
    landing = None

    def bio() -> dict:
        nonlocal landing
        if landing is None:
            landing = landing_bio(client, player_id)
        return landing

    first = localized((roster_row or stats_row or {}).get("firstName"))
    last = localized((roster_row or stats_row or {}).get("lastName"))
    if not first or not last:
        info = bio()
        first = localized(info.get("firstName"))
        last = localized(info.get("lastName"))
    if not first or not last:
        skipped.append(f"{team} {player_id}: missing official name")
        return None

    shoots = (roster_row or {}).get("shootsCatches")
    weight = (roster_row or {}).get("weightInPounds")
    pos_code = (roster_row or {}).get("positionCode")
    if stats_row and stats_row.get("_goalie"):
        pos_code = "G"
    if not pos_code and stats_row:
        pos_code = stats_row.get("positionCode") or ("G" if stats_row.get("_goalie") else None)
    if not shoots or weight is None or not pos_code:
        info = bio()
        shoots = shoots or info.get("shootsCatches")
        weight = weight if weight is not None else info.get("weightInPounds")
        pos_code = pos_code or info.get("position")
    if player_id in MANUAL_HANDEDNESS:
        shoots = MANUAL_HANDEDNESS[player_id]
    handedness_fallback = False
    if not shoots:
        shoots = "L"
        handedness_fallback = True
    if not pos_code:
        skipped.append(f"{team} {player_id} {first} {last}: missing position")
        return None

    jersey = None
    played = int((stats_row or {}).get("gamesPlayed") or 0)
    if played > 0:
        jersey = jersey_from_boxscore(client, player_id, team)
    elif roster_row and roster_row.get("sweaterNumber") is not None:
        jersey = int(roster_row["sweaterNumber"])
    if jersey is None and player_id in MANUAL_JERSEY:
        jersey = MANUAL_JERSEY[player_id]
    if jersey is None:
        skipped.append(f"{team} {player_id} {first} {last}: no verified 2025-26 jersey")
        return None

    stats = {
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
    if stats_row:
        stats["games_played"] = int(stats_row.get("gamesPlayed") or 0)
        stats["pim"] = int(stats_row.get("penaltyMinutes") or 0)
        if stats_row.get("_goalie"):
            stats["wins"] = int(stats_row.get("wins") or 0)
            stats["losses"] = int(stats_row.get("losses") or 0)
            stats["shutouts"] = int(stats_row.get("shutouts") or 0)
            stats["gaa"] = float(stats_row.get("goalsAgainstAverage") or 0.0)
            stats["save_pct"] = float(stats_row.get("savePercentage") or 0.0)
        else:
            stats["goals"] = int(stats_row.get("goals") or 0)
            stats["assists"] = int(stats_row.get("assists") or 0)
            stats["points"] = int(stats_row.get("points") or 0)
            stats["plus_minus"] = int(stats_row.get("plusMinus") or 0)
            stats["shots"] = int(stats_row.get("shots") or 0)

    player = {
        "id": f"{team.lower()}-{player_id}",
        "nhl_player_id": player_id,
        "full_name": f"{first} {last}",
        "jersey_number": jersey,
        "position": position_from_api(str(pos_code), str(shoots)),
        "handedness": handedness_from_api(str(shoots)),
        "stats": stats,
    }
    if weight is not None:
        player["weight_lbs"] = int(weight)
    if handedness_fallback:
        unverified.append(
            {
                "league": "NHL",
                "team": team,
                "name": player["full_name"],
                "jersey": player["jersey_number"],
                "position": player["position"],
                "needs": "handedness",
                "fallback": "L",
                "included": True,
            }
        )
    return player


def import_team(client: NhlClient, abbrev: str, skipped: list[str],
                unverified: list[dict]) -> dict:
    meta = TEAMS[abbrev]
    roster = client.get(f"https://api-web.nhle.com/v1/roster/{abbrev}/{SEASON}")
    club_stats = client.get(f"https://api-web.nhle.com/v1/club-stats/{abbrev}/{SEASON}/2")
    if club_stats.get("season") not in (SEASON, int(SEASON)):
        raise RuntimeError(f"{abbrev} club-stats season mismatch: {club_stats.get('season')}")
    roster_players = roster_index(roster)
    stats_players = stats_index(club_stats)
    # Club-stats lists everyone who played for this club in 2025-26.
    # The season roster snapshot can also include later arrivals; keep a
    # roster-only player only when they did not play NHL games for another club.
    player_ids = set(stats_players)
    for pid, row in roster_players.items():
        if pid in stats_players:
            continue
        played_for = nhl_teams_played(client, pid)
        if played_for and abbrev not in played_for:
            skipped.append(
                f"{abbrev} {pid} {localized(row.get('firstName'))} "
                f"{localized(row.get('lastName'))}: 2025-26 games were for "
                f"{sorted(played_for)}"
            )
            continue
        player_ids.add(pid)
    players = []
    for player_id in player_ids:
        built = build_player(
            client, abbrev, player_id, roster_players.get(player_id),
            stats_players.get(player_id), skipped, unverified
        )
        if built:
            players.append(built)
    players.sort(key=lambda p: (p["position"] != "G", p["full_name"], p["id"]))
    if not any(p["position"] == "G" for p in players):
        raise RuntimeError(f"{abbrev} has no verified goalie")
    if len(players) < 6:
        raise RuntimeError(f"{abbrev} has only {len(players)} verified players")
    return {
        "id": abbrev.lower(),
        "league_id": "nhl",
        "city": meta["city"],
        "name": meta["name"],
        "abbrev": abbrev,
        "arena": meta["arena"],
        "home_color": meta["home"],
        "away_color": meta["away"],
        "players": players,
    }


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument(
        "--out",
        default=str(Path(__file__).resolve().parents[1] / "data" / "leagues" / "nhl_2025_26.json"),
    )
    parser.add_argument("--cache-dir", default="/tmp/nhl94_nhl_api_cache")
    args = parser.parse_args()

    client = NhlClient(Path(args.cache_dir))
    verify_standings(client)

    skipped: list[str] = []
    unverified: list[dict] = []
    teams = []
    for abbrev in TEAMS:
        print(f"importing {abbrev}...", file=sys.stderr)
        teams.append(import_team(client, abbrev, skipped, unverified))

    world = {
        "season": SEASON_LABEL,
        "comment": (
            "Official 2025-2026 NHL import. Player names, jerseys, and stats come "
            "from api-web.nhle.com roster, club-stats, landing, and boxscore endpoints. "
            "Missing handedness uses Left (L) and is listed in "
            "docs/UNVERIFIED_PLAYERS.md. Full season rosters are kept here; the NHL '94 "
            "encoder selects a match-ready 26-man subset."
        ),
        "source": {
            "roster": "https://api-web.nhle.com/v1/roster/<TEAM>/20252026",
            "club_stats": "https://api-web.nhle.com/v1/club-stats/<TEAM>/20252026/2",
            "standings": f"https://api-web.nhle.com/v1/standings/{STANDINGS_DATE}",
        },
        "leagues": [
            {
                "id": "nhl",
                "name": "National Hockey League",
                "short_name": "NHL",
                "country": "USA/Canada",
                "pyramid_id": "nhl",
                "tier": 1,
                "rink_standard": "nhl",
                "rules": {"notes": "Closed NHL pyramid. 2025-2026 32-team league."},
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
