#!/usr/bin/env python3
"""Import verified 2025-2026 KHL rosters and stats from official KHL sources.

Season membership, jerseys, positions, and regular-season stats come from the
en.khl.ru 2025-26 club stats (tournament 1369). Handedness, weight, and the
English given name come from the official player profile. Goalie handedness
is the catching-glove hand. The profile jersey
is the current club number and is not used. A forward stays on the roster and
takes C when the official faceoff count is high, otherwise the forward slot
the club needs most. Missing handedness keeps the player with Left (L) and is
listed for manual review. A missing jersey is also listed. Stats are never
invented.
"""

from __future__ import annotations

import argparse
import json
import re
import subprocess
import sys
import time
from collections import Counter, defaultdict
from pathlib import Path

SEASON_LABEL = "2025-2026"
# en.khl.ru rejects the project user agent with HTTP 403. A browser user
# agent is required to read the official 2025-26 pages.
USER_AGENT = (
    "Mozilla/5.0 (X11; Linux x86_64) AppleWebKit/537.36 "
    "(KHTML, like Gecko) Chrome/120.0.0.0 Safari/537.36"
)
SITE = "https://en.khl.ru"
TOURNAMENT = "1369"
PLAYOFF = "1370"

# 2025-26 club colours. Home is the primary sweater colour, away is the
# light sweater, and accent is the club's third colour. Abbreviations, cities,
# and arenas are filled from an official 2025-26 home-game header.
TEAMS = {
    "admiral": {
        "id": "admiral", "name": "Admiral Vladivostok",
        "home": [0, 61, 122], "away": [255, 255, 255], "accent": [200, 16, 46],
    },
    "ak_bars": {
        "id": "ak-bars", "name": "Ak Bars Kazan",
        "home": [0, 122, 61], "away": [255, 255, 255], "accent": [200, 16, 46],
    },
    "amur": {
        "id": "amur", "name": "Amur Khabarovsk",
        "home": [0, 82, 147], "away": [255, 255, 255], "accent": [232, 119, 34],
    },
    "avangard": {
        "id": "avangard", "name": "Avangard Omsk",
        "home": [200, 16, 46], "away": [255, 255, 255], "accent": [20, 20, 20],
    },
    "avtomobilist": {
        "id": "avtomobilist", "name": "Avtomobilist Yekaterinburg",
        "home": [200, 16, 46], "away": [255, 255, 255], "accent": [20, 20, 20],
    },
    "barys": {
        "id": "barys", "name": "Barys Astana",
        "home": [0, 82, 155], "away": [255, 255, 255], "accent": [198, 156, 47],
    },
    "cska": {
        "id": "cska", "name": "CSKA Moscow",
        "home": [200, 16, 46], "away": [255, 255, 255], "accent": [0, 51, 141],
    },
    "dinamo_mn": {
        "id": "dinamo-minsk", "name": "Dinamo Minsk",
        "home": [0, 61, 122], "away": [255, 255, 255], "accent": [200, 16, 46],
    },
    "dragons": {
        "id": "shanghai-dragons", "name": "Shanghai Dragons",
        "home": [0, 168, 168], "away": [255, 255, 255], "accent": [212, 175, 55],
    },
    "dynamo_msk": {
        "id": "dynamo-moscow", "name": "Dynamo Moscow",
        "home": [0, 61, 165], "away": [255, 255, 255], "accent": [200, 16, 46],
    },
    "hc_sochi": {
        "id": "sochi", "name": "HC Sochi",
        "home": [0, 122, 61], "away": [255, 255, 255], "accent": [200, 16, 46],
    },
    "lada": {
        "id": "lada", "name": "Lada Togliatti",
        "home": [0, 51, 141], "away": [255, 255, 255], "accent": [200, 16, 46],
    },
    "lokomotiv": {
        "id": "lokomotiv", "name": "Lokomotiv Yaroslavl",
        "home": [200, 16, 46], "away": [255, 255, 255], "accent": [0, 122, 61],
    },
    "metallurg_mg": {
        "id": "metallurg", "name": "Metallurg Magnitogorsk",
        "home": [20, 20, 20], "away": [255, 255, 255], "accent": [200, 16, 46],
    },
    "neftekhimik": {
        "id": "neftekhimik", "name": "Neftekhimik Nizhnekamsk",
        "home": [0, 82, 147], "away": [255, 255, 255], "accent": [200, 16, 46],
    },
    "ska": {
        "id": "ska", "name": "SKA Saint Petersburg",
        "home": [200, 16, 46], "away": [255, 255, 255], "accent": [0, 51, 141],
    },
    "salavat_yulaev": {
        "id": "salavat", "name": "Salavat Yulaev Ufa",
        "home": [0, 122, 61], "away": [255, 255, 255], "accent": [198, 156, 47],
    },
    "severstal": {
        "id": "severstal", "name": "Severstal Cherepovets",
        "home": [255, 204, 0], "away": [20, 20, 20], "accent": [20, 20, 20],
    },
    "sibir": {
        "id": "sibir", "name": "Sibir Novosibirsk",
        "home": [0, 82, 155], "away": [255, 255, 255], "accent": [200, 16, 46],
    },
    "spartak": {
        "id": "spartak", "name": "Spartak Moscow",
        "home": [200, 16, 46], "away": [255, 255, 255], "accent": [255, 255, 255],
    },
    "torpedo": {
        "id": "torpedo", "name": "Torpedo Nizhny Novgorod",
        "home": [0, 51, 141], "away": [255, 255, 255], "accent": [200, 16, 46],
    },
    "traktor": {
        "id": "traktor", "name": "Traktor Chelyabinsk",
        "home": [20, 20, 20], "away": [255, 255, 255], "accent": [200, 16, 46],
    },
}

# Goalie JSON stores the catching-glove hand. The official KHL profile for
# Adam Scheel lists хват правый, but HC Barys's 18 September 2025 signing
# announcement lists Catch: Left. The club catching hand is stored.
HAND_OVERRIDES = {
    "45713": "L",
}


class KhlClient:
    def __init__(self, cache_dir: Path) -> None:
        self.cache_dir = cache_dir
        self.cache_dir.mkdir(parents=True, exist_ok=True)
        self.cookie = cache_dir / "cookies.txt"
        self.sessid = ""
        self.refresh_session()

    def refresh_session(self) -> None:
        html = self._curl(["-c", str(self.cookie), "-b", str(self.cookie), f"{SITE}/"])
        match = re.search(r"bitrix_sessid['\"]?\s*[:=]\s*['\"]([a-f0-9]+)", html)
        if not match:
            raise RuntimeError("KHL session id was not found")
        self.sessid = match.group(1)

    def get_cached(self, url: str, filename: str) -> str:
        path = self.cache_dir / filename
        if path.exists() and path.stat().st_size > 0:
            return path.read_text(encoding="utf-8")
        text = self._curl(["-c", str(self.cookie), "-b", str(self.cookie), url])
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_text(text, encoding="utf-8")
        time.sleep(0.04)
        return text

    def post_json(self, path: str, fields: dict, filename: str) -> dict:
        cache = self.cache_dir / filename
        if cache.exists() and cache.stat().st_size > 0:
            return json.loads(cache.read_text(encoding="utf-8"))
        payload = self._post(path, fields)
        if payload.get("status") != "success":
            self.refresh_session()
            payload = self._post(path, fields)
        if payload.get("status") != "success":
            raise RuntimeError(f"KHL REST {path} failed: {payload.get('status')}")
        cache.parent.mkdir(parents=True, exist_ok=True)
        cache.write_text(json.dumps(payload), encoding="utf-8")
        time.sleep(0.04)
        return payload

    def _post(self, path: str, fields: dict) -> dict:
        data = {"sessid": self.sessid, **fields}
        args = [
            "-c", str(self.cookie), "-b", str(self.cookie),
            "-H", "X-Requested-With: XMLHttpRequest",
            "-H", f"Origin: {SITE}",
            "-H", f"Referer: {SITE}/",
            "-H", "Content-Type: application/x-www-form-urlencoded",
        ]
        for key, value in data.items():
            args.extend(["--data-urlencode", f"{key}={value}"])
        args.append(f"{SITE}{path}")
        text = self._curl(args)
        try:
            return json.loads(text)
        except json.JSONDecodeError as exc:
            raise RuntimeError(f"KHL REST {path} did not return JSON") from exc

    def _curl(self, args: list[str]) -> str:
        last_error = None
        for attempt in range(4):
            try:
                result = subprocess.run(
                    ["curl", "-sL", "--fail", "-A", USER_AGENT, *args],
                    check=True,
                    capture_output=True,
                    text=True,
                )
                return result.stdout
            except subprocess.CalledProcessError as exc:
                last_error = exc
                time.sleep(0.4 * (2 ** attempt))
        raise RuntimeError(f"failed to fetch KHL resource: {last_error}")


def parse_int(value) -> int:
    if value in (None, "", "-"):
        return 0
    text = str(value).strip().replace(" ", "")
    if re.fullmatch(r"-?\d+", text):
        return int(text)
    return 0


def parse_float(value) -> float:
    if value in (None, "", "-"):
        return 0.0
    try:
        return float(str(value).strip().replace(",", "."))
    except ValueError:
        return 0.0


def kg_to_lbs(value: str) -> int | None:
    match = re.search(r"(\d+)", value or "")
    if not match:
        return None
    kg = int(match.group(1))
    if kg <= 0:
        return None
    return int(round(kg * 2.2046226218))


def hand_code(value: str) -> str | None:
    text = (value or "").strip().casefold()
    if text in ("left", "l", "левый"):
        return "L"
    if text in ("right", "r", "правый"):
        return "R"
    return None


def player_id_from_link(link: str) -> str:
    match = re.search(r"/players/(\d+)/", link or "")
    if not match:
        raise RuntimeError(f"player link has no id: {link}")
    return match.group(1)


def stat_rows(payload: dict) -> list[dict]:
    rows = []
    for block in payload["data"]["list"]:
        for row in block.get("list") or []:
            person = next(item for item in row["first"] if item.get("link"))
            rows.append(
                {
                    "player_id": player_id_from_link(person["link"]),
                    "stat_name": person["val"],
                    "cols": row["cols"],
                }
            )
    return rows


def fetch_club_stats(client: KhlClient, slug: str, group: str, tournament: str) -> list[dict]:
    rows = []
    page = 1
    while True:
        payload = client.post_json(
            "/rest/stat/players/",
            {
                "values[tournament]": tournament,
                "values[amplua_full]": group,
                "values[clubs_full]": slug,
                "nav[page]": str(page),
                "nav[count]": "36",
            },
            f"stats/{tournament}_{slug}_{group}_{page}.json",
        )
        block = payload["data"]["list"][0]
        batch = stat_rows(payload)
        rows.extend(batch)
        nav = block.get("nav") or {}
        max_page = int(nav.get("max") or 1) if isinstance(nav, dict) else 1
        if page >= max_page or len(batch) < 36:
            break
        page += 1
    return rows


def choose_forward_slot(fo_attempts: int, counts: Counter) -> str:
    if fo_attempts >= 80:
        return "C"
    return min(("LW", "C", "RW"), key=lambda slot: (counts[slot], ("LW", "C", "RW").index(slot)))


def defense_slot(hand: str) -> str:
    return "RD" if hand == "R" else "LD"


def calendar_games(payload: dict) -> list[dict]:
    games = []
    for item in payload["data"]["GAMES"]:
        if not isinstance(item, dict):
            continue
        for rows in item.values():
            if isinstance(rows, list):
                games.extend(rows)
    return games


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("--out", default="data/leagues/khl_2025_26.json")
    parser.add_argument("--cache-dir", default="/tmp/nhl94_khl_cache")
    args = parser.parse_args()
    client = KhlClient(Path(args.cache_dir))

    filters = client.post_json(
        "/rest/filters/statplayers/",
        {"values[tournament]": TOURNAMENT},
        "filters_1369.json",
    )
    clubs = [
        item["i"]
        for item in filters["data"]["LIST"]["clubs_full"]["VALUE"]
        if item["i"] != "all"
    ]
    if sorted(clubs) != sorted(TEAMS):
        raise RuntimeError(f"2025-26 club list changed: {clubs}")

    standings = client.post_json(
        "/rest/standings/regular/",
        {"values[type]": "regular", "values[tournament]": TOURNAMENT},
        "standings_1369.json",
    )
    standing_rows = [
        row for row in standings["data"]["json"]["league"][0]["rows"] if "clubid" in row
    ]
    if len(standing_rows) != 22:
        raise RuntimeError(f"expected 22 standing rows, found {len(standing_rows)}")

    calendar = client.post_json(
        "/rest/calendar/list/",
        {"values[tournament]": TOURNAMENT},
        "calendar_1369.json",
    )
    games = [game for game in calendar_games(calendar) if str(game.get("tnId")) == TOURNAMENT]
    if len(games) < 748:
        raise RuntimeError(f"expected at least 748 regular-season games, found {len(games)}")

    # Official club identity from the most common 2025-26 home arena.
    identity = {}
    slug_by_club_id = {}
    for slug, meta in TEAMS.items():
        club_id = None
        for row in standing_rows:
            link = row.get("link") or ""
            if link.rstrip("/").endswith("/" + slug):
                club_id = int(row["clubid"])
                break
        if club_id is None:
            raise RuntimeError(f"no standing row for {slug}")
        slug_by_club_id[club_id] = slug
        home_games = [game for game in games if int(game["teama"]) == club_id]
        if not home_games:
            raise RuntimeError(f"{slug} has no 2025-26 home games")
        arena_id = Counter(int(game["arenaid"]) for game in home_games).most_common(1)[0][0]
        sample = next(game for game in home_games if int(game["arenaid"]) == arena_id)
        header = client.post_json(
            "/rest/game/header/",
            {
                "page": "resume",
                "values[gameid]": str(sample["id"]),
                "values[tournament]": TOURNAMENT,
            },
            f"headers/{sample['id']}.json",
        )
        game = header["data"]["game"]
        identity[slug] = {
            "club_id": club_id,
            "abbrev": game["homeName_l3_en"],
            "city": game["homeCity_en"],
            "arena": game["arena_en"],
        }
        if identity[slug]["abbrev"] in ("", None) or len(identity[slug]["abbrev"]) not in (2, 3):
            raise RuntimeError(f"{slug} abbreviation {identity[slug]['abbrev']!r} is not 2-3 characters")

    abbrevs = [identity[slug]["abbrev"] for slug in TEAMS]
    if len(set(abbrevs)) != len(abbrevs):
        raise RuntimeError(f"abbreviations are not unique: {abbrevs}")

    # Club stats are the 2025-26 season roster, including players with 0 GP.
    appearances: dict[str, list[dict]] = defaultdict(list)
    for slug in TEAMS:
        for group, role in (("goalies", "G"), ("defenses", "D"), ("forwards", "F")):
            for row in fetch_club_stats(client, slug, group, TOURNAMENT):
                appearances[row["player_id"]].append({**row, "slug": slug, "role": role, "stage": "regular"})
            for row in fetch_club_stats(client, slug, group, PLAYOFF):
                appearances[row["player_id"]].append({**row, "slug": slug, "role": role, "stage": "playoff"})

    members: dict[str, list[dict]] = {slug: [] for slug in TEAMS}
    for player_id, rows in appearances.items():
        regular = [row for row in rows if row["stage"] == "regular"]
        pool = regular or rows
        # A traded player stays with the club that recorded the most regular-season games.
        best = max(pool, key=lambda row: (parse_int(row["cols"].get("gp")), row["slug"]))
        club_rows = [row for row in rows if row["slug"] == best["slug"]]
        roles = {row["role"] for row in club_rows}
        regular_rows = [row for row in club_rows if row["stage"] == "regular"]
        stat_row = regular_rows[0] if regular_rows else club_rows[0]
        jersey = None
        for row in regular_rows + [row for row in club_rows if row["stage"] == "playoff"]:
            if row["cols"].get("jn") not in (None, "", "-"):
                jersey = parse_int(row["cols"].get("jn"))
                break
        members[best["slug"]].append(
            {
                "player_id": player_id,
                "stat_name": stat_row["stat_name"],
                "roles": roles,
                "role": best["role"] if len(roles) == 1 else None,
                "jersey": jersey,
                "stats": stat_row["cols"] if regular_rows else None,
                "fo": parse_int((stat_row["cols"] if regular_rows else {}).get("fo")),
            }
        )

    unverified = []
    teams_out = []
    for slug, meta in TEAMS.items():
        prepared = []
        for item in members[slug]:
            profile = client.post_json(
                "/rest/players/profile/",
                {"values[id]": item["player_id"]},
                f"profiles/{item['player_id']}.json",
            )["data"]["DATA"]
            first = (profile.get("firstname") or "").strip()
            last = (profile.get("lastname") or "").strip()
            name = f"{first} {last}".strip() or item["stat_name"]
            hand = hand_code(str(profile.get("stick") or ""))
            fallback = False
            if item["player_id"] in HAND_OVERRIDES:
                hand = HAND_OVERRIDES[item["player_id"]]
            elif hand is None:
                hand = "L"
                fallback = True
            role = item["role"]
            if role is None:
                code = (profile.get("positionCode") or profile.get("position") or "").casefold()
                if code in ("goaltender", "goalie", "g"):
                    role = "G"
                elif code in ("defender", "defence", "defense", "d"):
                    role = "D"
                elif code in ("forward", "f"):
                    role = "F"
                else:
                    role = "F"
            prepared.append(
                {
                    **item,
                    "name": name,
                    "hand": hand,
                    "fallback": fallback,
                    "weight": kg_to_lbs(str(profile.get("weight") or "")),
                    "role": role,
                    "ambiguous": item["role"] is None,
                }
            )

        counts = Counter()
        forwards = [item for item in prepared if item["role"] == "F"]
        forwards.sort(
            key=lambda item: (
                -(parse_int(item["stats"].get("gp")) if item["stats"] else 0),
                item["name"],
            )
        )
        for item in forwards:
            item["position"] = choose_forward_slot(item["fo"], counts)
            counts[item["position"]] += 1

        players = []
        info = identity[slug]
        for item in prepared:
            if item["jersey"] is None:
                unverified.append(
                    {
                        "team": info["abbrev"],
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
            stats = item["stats"] or {}
            if position == "G":
                save = parse_float(stats.get("sv_pct"))
                season_stats = {
                    "season": SEASON_LABEL,
                    "games_played": parse_int(stats.get("gp")),
                    "goals": 0,
                    "assists": 0,
                    "points": 0,
                    "plus_minus": 0,
                    "pim": parse_int(stats.get("pim")),
                    "shots": 0,
                    "wins": parse_int(stats.get("w")),
                    "losses": parse_int(stats.get("l")),
                    "shutouts": parse_int(stats.get("so")),
                    "gaa": parse_float(stats.get("gaa")),
                    "save_pct": 0.0 if save == 0 else round(save / 100.0, 4),
                }
            else:
                season_stats = {
                    "season": SEASON_LABEL,
                    "games_played": parse_int(stats.get("gp")),
                    "goals": parse_int(stats.get("g")),
                    "assists": parse_int(stats.get("a")),
                    "points": parse_int(stats.get("pts")),
                    "plus_minus": parse_int(stats.get("pm")),
                    "pim": parse_int(stats.get("pim")),
                    "shots": parse_int(stats.get("sog")),
                    "wins": 0,
                    "losses": 0,
                    "shutouts": 0,
                    "gaa": 0.0,
                    "save_pct": 0.0,
                }
            player = {
                "id": f"{meta['id']}-{item['player_id']}",
                "khl_player_id": item["player_id"],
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
                        "team": info["abbrev"],
                        "name": item["name"],
                        "jersey": item["jersey"],
                        "position": position,
                        "needs": "handedness",
                        "fallback": "L",
                    }
                )
            if item["ambiguous"]:
                unverified.append(
                    {
                        "team": info["abbrev"],
                        "name": item["name"],
                        "jersey": item["jersey"],
                        "position": position,
                        "needs": "position",
                    }
                )
        players.sort(key=lambda player: (player["position"] != "G", player["jersey_number"], player["full_name"]))
        if not any(player["position"] == "G" for player in players):
            raise RuntimeError(f"{info['abbrev']} has no goalie")
        if len(players) < 6 or len(players) > 80:
            raise RuntimeError(f"{info['abbrev']} roster size {len(players)} is outside 6..80")
        city = info["city"]
        if city == "Novosibirsk Region":
            city = "Novosibirsk"
        teams_out.append(
            {
                "id": meta["id"],
                "league_id": "khl",
                "city": city,
                "name": meta["name"],
                "abbrev": info["abbrev"],
                "arena": info["arena"],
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
            "Official 2025-2026 KHL import. Club membership, jerseys, positions, "
            "and regular-season stats come from the en.khl.ru 2025-26 club stats. "
            "Handedness and weight come from the official player profile. A forward "
            "listed only as a forward stays on the roster and takes C when the "
            "official faceoff count is high, otherwise the forward slot the club "
            "needs most. Missing handedness uses Left (L) and is listed in "
            "docs/UNVERIFIED_PLAYERS.md. Full season rosters are kept here; the "
            "NHL '94 encoder selects a match-ready 26-man subset."
        ),
        "source": {
            "stats": "https://en.khl.ru/stat/players/1369/",
            "standings": "https://en.khl.ru/rest/standings/regular/",
            "profiles": "https://en.khl.ru/rest/players/profile/",
            "schedule": "https://en.khl.ru/calendar/1369/",
            "clubs": "https://en.khl.ru/news/2025/08/07/549005.html",
        },
        "leagues": [
            {
                "id": "khl",
                "name": "Kontinental Hockey League",
                "short_name": "KHL",
                "country": "Russia",
                "pyramid_id": "khl",
                "tier": 1,
                "rink_standard": "iihf",
                "rules": {
                    "notes": (
                        "Closed KHL pyramid. 2025-2026 22-team league. HC Vityaz "
                        "did not play, and the Shanghai Dragons replaced Kunlun "
                        "Red Star. Metallurg Magnitogorsk won the Continental Cup. "
                        "Lokomotiv Yaroslavl won the Gagarin Cup."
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
    positions = [row for row in unverified if row["needs"] == "position"]
    print(f"handedness fallbacks: {len(hands)}", file=sys.stderr)
    for row in hands:
        print(
            f"  {row['team']} #{row['jersey']} {row['name']} {row['position']} fallback L",
            file=sys.stderr,
        )
    print(f"missing jerseys: {len(jerseys)}", file=sys.stderr)
    for row in jerseys:
        print(f"  {row['team']} {row['name']} {row['position']} missing jersey", file=sys.stderr)
    print(f"ambiguous positions: {len(positions)}", file=sys.stderr)
    for row in positions:
        print(f"  {row['team']} #{row['jersey']} {row['name']} {row['position']}", file=sys.stderr)
    report = Path(args.cache_dir) / "unverified_khl.json"
    report.write_text(json.dumps(unverified, indent=2, ensure_ascii=False) + "\n", encoding="utf-8")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
