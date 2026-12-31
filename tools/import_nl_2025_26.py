#!/usr/bin/env python3
"""Import verified 2025-2026 Swiss National League rosters and stats.

Primary source is the official nationalleague.ch API: season 2026
(2025/2026), regular-season phase 4940. Anyone who dressed takes the sweater
from that club's last 2025-26 regular-season boxscore, because the season
player list can keep a later or placeholder number. Handedness, specific
position, and weight come from EliteProspects 2025-26 season rosters when a
local cache or live page is available, then from Benchrates 2025-26 club
rosters matched on name and birth date. If a forward is listed only as F,
the specific LW/C/RW comes from that player's 2025-26 SIHF regular-season
lineups when one position has a strict majority. Missing handedness keeps
the player with Left (`L`) and is listed for manual review. Jersey
numbers and stats are never invented. A player without a verified 2025-26
jersey is omitted.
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
from datetime import datetime
from html.parser import HTMLParser
from pathlib import Path

SEASON_LABEL = "2025-2026"
SEASON_ID = 2026
PHASE_ID = 4940
REGULAR_COMPETITION = "1105"
REGULAR_START = "2025-09-09"
REGULAR_END = "2026-03-09"
USER_AGENT = "NHL94WorldEdition/0.1 (noncommercial fan project)"
API = "https://www.nationalleague.ch/api"
BENCH = "https://benchrates.com"
SIHF_LINEUP = "https://www.sihf.ch/de/game-center/game/aufstellung"
SIHF_POSITION = {
    "Stürmer Mitte": "C",
    "Stürmer links": "LW",
    "Stürmer rechts": "RW",
    "Verteidiger links": "LD",
    "Verteidiger rechts": "RD",
    "Goalies": "G",
}

# Identity from the official 2025-26 regular-season club list and home arenas
# (26 home games each). Abbreviations are 2-3 ASCII characters for NHL '94.
# Home/away RGB values are sampled from the 2025-26 Watson kit photos.
TEAMS = {
    "103144": {
        "code": "HCA", "id": "ajoie", "city": "Porrentruy", "name": "HC Ajoie",
        "abbrev": "AJO", "arena": "Raiffeisen Arena",
        "home": [248, 215, 53], "away": [240, 235, 235],
        "ep": "HCA", "bench": "hc-ajoie",
    },
    "101152": {
        "code": "HCAP", "id": "ambri", "city": "Ambrì", "name": "HC Ambrì-Piotta",
        "abbrev": "AMB", "arena": "Gottardo Arena",
        "home": [39, 43, 49], "away": [230, 230, 230],
        "ep": "HCAP", "bench": "hc-ambri-piotta",
    },
    "102126": {
        "code": "SCB", "id": "bern", "city": "Bern", "name": "SC Bern",
        "abbrev": "SCB", "arena": "PostFinance Arena",
        "home": [13, 20, 22], "away": [230, 198, 47],
        "ep": "SCB", "bench": "sc-bern",
    },
    "102128": {
        "code": "EHCB", "id": "biel", "city": "Biel/Bienne", "name": "EHC Biel-Bienne",
        "abbrev": "BIE", "arena": "Tissot Arena",
        "home": [248, 62, 49], "away": [251, 251, 251],
        "ep": "EHCB", "bench": "ehc-biel-bienne",
    },
    "101151": {
        "code": "HCD", "id": "davos", "city": "Davos", "name": "HC Davos",
        "abbrev": "HCD", "arena": "zondacrypto-Arena",
        "home": [43, 54, 93], "away": [234, 199, 71],
        "ep": "HCD", "bench": "hc-davos",
    },
    "103138": {
        "code": "FRI", "id": "fribourg", "city": "Fribourg", "name": "HC Fribourg-Gottéron",
        "abbrev": "FRI", "arena": "BCF Arena",
        "home": [42, 44, 44], "away": [191, 187, 190],
        "ep": "FRI", "bench": "hc-fribourg-gotteron",
    },
    "103140": {
        "code": "GSHC", "id": "geneve", "city": "Genève", "name": "Genève-Servette HC",
        "abbrev": "GSC", "arena": "Les Vernets",
        "home": [158, 49, 33], "away": [210, 217, 210],
        "ep": "GSHC", "bench": "geneve-servette-hc",
    },
    "101149": {
        "code": "EHCK", "id": "kloten", "city": "Kloten", "name": "EHC Kloten",
        "abbrev": "KLO", "arena": "SWISS Arena",
        "home": [56, 56, 137], "away": [243, 240, 241],
        "ep": "EHCK", "bench": "ehc-kloten",
    },
    "103141": {
        "code": "LHC", "id": "lausanne", "city": "Lausanne", "name": "Lausanne HC",
        "abbrev": "LAU", "arena": "Vaudoise Aréna",
        "home": [240, 7, 52], "away": [236, 232, 231],
        "ep": "LHC", "bench": "lausanne-hc",
    },
    "101150": {
        "code": "HCL", "id": "lugano", "city": "Lugano", "name": "HC Lugano",
        "abbrev": "LUG", "arena": "Cornèr Arena",
        "home": [33, 31, 36], "away": [236, 239, 248],
        "ep": "HCL", "bench": "hc-lugano",
    },
    "101060": {
        "code": "SCRJ", "id": "rapperswil", "city": "Rapperswil-Jona",
        "name": "SC Rapperswil-Jona Lakers",
        "abbrev": "SCR", "arena": "St.Galler Kantonalbank Arena",
        "home": [180, 59, 48], "away": [221, 217, 216],
        "ep": "SCRJ", "bench": "sc-rapperswil-jona-lakers",
    },
    "102127": {
        "code": "SCL", "id": "scl", "city": "Langnau im Emmental", "name": "SCL Tigers",
        "abbrev": "SCL", "arena": "emmental versicherung arena",
        "home": [176, 67, 55], "away": [249, 219, 86],
        "ep": "SCL", "bench": "scl-tigers",
    },
    "101144": {
        "code": "EVZ", "id": "zug", "city": "Zug", "name": "EV Zug",
        "abbrev": "EVZ", "arena": "OYM hall",
        "home": [56, 88, 221], "away": [200, 205, 205],
        "ep": "EVZ", "bench": "ev-zug",
    },
    "101139": {
        "code": "ZSC", "id": "zsc", "city": "Zürich", "name": "ZSC Lions",
        "abbrev": "ZSC", "arena": "Swiss Life Arena",
        "home": [46, 52, 86], "away": [228, 222, 227],
        "ep": "ZSC", "bench": "zsc-lions",
    },
}

# Official API spellings that differ from the EliteProspects 2025-26 roster name.
# Each alias is the same player: matching birth date, club, and 2025-26 jersey.
# the maintainer's 2025-26 manual verifications. These survive a refresh when the
# season list still has number 0, a generic F, or no shoots value.
MANUAL_JERSEY = {
    "326156": 13,  # Nils Saladin, SCR
}
MANUAL_POSITION = {
    "326156": "LW",  # SCR needs left-wing depth
    "319747": "C",  # Levin Moser
    "347686": "RW",  # Villiam Haag
    "333574": "C",  # Jarno Kärki
    "322193": "LD",  # Gian Keller, shoots L; KLO needs left-defence depth
    "322501": "C",  # Aris Conceprio
    "319609": "RW",  # Manuele Tallarico; AMB needs right-wing depth
    "327290": "RW",  # Dominik Binias; FRI needs right-wing depth
}
MANUAL_HANDEDNESS = {
    "140420": "L",  # Fabio Haller
    "315275": "L",  # Hugo Cerviño
    "319523": "L",  # Nassim Jaafri-Hayani
    "314032": "L",  # Aris Häfliger
    "332346": "L",  # Olmo Albis
    "321353": "L",  # Louis Wehrli
    "314249": "L",  # Lucas Rötheli
    "321865": "L",  # Santo Simmchen
    "321736": "L",  # Alessio Guignard
    "314747": "L",  # Ludovic Hauser
    "319659": "L",  # Aaron Till Theler
    "302335": "L",  # Alain Bircher
    "327844": "L",  # Edoardo Berti
    "322240": "L",  # Guus Van der Kaaij
    "321749": "L",  # Cedric Gerber
    "309942": "L",  # Sacha Berthoud
    "322002": "L",  # Ianfranco Vargas Sanchez
    "326156": "L",  # Nils Saladin
    "319747": "R",  # Levin Moser
    "347686": "R",  # Villiam Haag
    "333574": "L",  # Jarno Kärki
    "322193": "L",  # Gian Keller
    "322501": "R",  # Aris Conceprio
    "319609": "L",  # Manuele Tallarico
    "327290": "R",  # Dominik Binias
}

NAME_ALIASES = {
    ("christopher didomenico", "1989-02-20"): "chris didomenico",
    ("aleksandr iakovenko", "1998-02-22"): "alexander yakovenko",
    ("harrison luc schreiber", "2001-07-06"): "harrison schreiber",
    ("claude c paschoud", "1994-04-03"): "claude curdin paschoud",
    ("claude-c paschoud", "1994-04-03"): "claude curdin paschoud",
}

EP_URLS = {
    "HCA": "https://www.eliteprospects.com/team/257/hc-ajoie/2025-2026",
    "HCAP": "https://www.eliteprospects.com/team/107/hc-ambri-piotta/2025-2026",
    "SCB": "https://www.eliteprospects.com/team/108/sc-bern/2025-2026",
    "EHCB": "https://www.eliteprospects.com/team/918/ehc-biel/2025-2026",
    "HCD": "https://www.eliteprospects.com/team/110/hc-davos/2025-2026",
    "FRI": "https://www.eliteprospects.com/team/111/hc-fribourg-gotteron/2025-2026",
    "GSHC": "https://www.eliteprospects.com/team/260/geneve-servette-hc/2025-2026",
    "EHCK": "https://www.eliteprospects.com/team/112/ehc-kloten/2025-2026",
    "LHC": "https://www.eliteprospects.com/team/114/lausanne-hc/2025-2026",
    "HCL": "https://www.eliteprospects.com/team/115/hc-lugano/2025-2026",
    "SCRJ": "https://www.eliteprospects.com/team/116/rapperswil-jona-lakers/2025-2026",
    "SCL": "https://www.eliteprospects.com/team/608/scl-tigers/2025-2026",
    "EVZ": "https://www.eliteprospects.com/team/117/ev-zug/2025-2026",
    "ZSC": "https://www.eliteprospects.com/team/118/zsc-lions/2025-2026",
}


class HttpClient:
    def __init__(self, cache_dir: Path, pause_s: float = 0.05) -> None:
        self.cache_dir = cache_dir
        self.pause_s = pause_s
        self.cache_dir.mkdir(parents=True, exist_ok=True)

    def _path(self, url: str, suffix: str) -> Path:
        key = re.sub(r"[^A-Za-z0-9._-]+", "_", url.replace("https://", ""))
        return self.cache_dir / f"{key}{suffix}"

    def get_json(self, url: str):
        path = self._path(url, ".json")
        if path.exists():
            return json.loads(path.read_text(encoding="utf-8"))
        payload = self._fetch(url, "application/json")
        data = json.loads(payload)
        path.write_text(json.dumps(data), encoding="utf-8")
        return data

    def get_text(self, url: str) -> str | None:
        path = self._path(url, ".html")
        if path.exists():
            return path.read_text(encoding="utf-8")
        try:
            text = self._fetch(url, "text/html")
        except RuntimeError:
            return None
        path.write_text(text, encoding="utf-8")
        return text

    def _fetch(self, url: str, accept: str) -> str:
        req = urllib.request.Request(
            url, headers={"User-Agent": USER_AGENT, "Accept": accept}
        )
        last_error = None
        for attempt in range(4):
            try:
                with urllib.request.urlopen(req, timeout=40) as response:
                    text = response.read().decode("utf-8", "replace")
                time.sleep(self.pause_s)
                return text
            except (urllib.error.URLError, TimeoutError) as exc:
                last_error = exc
                time.sleep(0.4 * (2 ** attempt))
        raise RuntimeError(f"failed to fetch {url}: {last_error}")


def normalize_name(value: str) -> str:
    text = unicodedata.normalize("NFKD", value or "")
    text = "".join(ch for ch in text if not unicodedata.combining(ch))
    text = text.replace("'", "").replace("’", "").replace(".", " ")
    return " ".join(text.casefold().split())


def parse_int(value) -> int | None:
    if value in (None, "", "-", "0", 0):
        return None
    try:
        number = int(str(value).strip().lstrip("#"))
    except ValueError:
        return None
    if number <= 0 or number > 99:
        return None
    return number


def parse_weight_lbs(value) -> int | None:
    if value in (None, "", "-"):
        return None
    text = str(value)
    match = re.search(r"(\d+)\s*lbs", text, re.I)
    if match:
        return int(match.group(1))
    match = re.search(r"(\d+)\s*kg", text, re.I)
    if match:
        return int(round(int(match.group(1)) * 2.2046226218))
    if re.fullmatch(r"\d+", text.strip()):
        pounds = int(text.strip())
        return pounds if 100 <= pounds <= 300 else None
    return None


def shoots_code(value: str) -> str | None:
    text = (value or "").strip().upper()
    if text in ("L", "LEFT", "CATCHES LEFT"):
        return "L"
    if text in ("R", "RIGHT", "CATCHES RIGHT"):
        return "R"
    if text.startswith("LEFT"):
        return "L"
    if text.startswith("RIGHT"):
        return "R"
    return None


def position_tokens(raw: str) -> list[str]:
    text = (raw or "").upper()
    text = text.replace("GOALKEEPER", "G").replace("GOALIE", "G")
    text = text.replace("DEFENSE", "D").replace("DEFENCE", "D").replace("DEFENDER", "D")
    parts = re.split(r"[/|,]", text)
    tokens = []
    for part in parts:
        token = re.sub(r"[^A-Z]", "", part)
        if token:
            tokens.append(token)
    return tokens


def specific_forward_position(raw: str) -> str | None:
    for token in position_tokens(raw):
        if token in ("C", "CE"):
            return "C"
        if token == "LW":
            return "LW"
        if token == "RW":
            return "RW"
    return None


def defense_position(shoots: str) -> str:
    return "LD" if shoots == "L" else "RD"


def verify_season(client: HttpClient) -> None:
    meta = client.get_json(f"{API}/content/metadata")
    seasons = {int(row["id"]): row.get("name") for row in meta.get("seasons") or []}
    phases = {int(row["id"]): row.get("name") for row in meta.get("phases") or []}
    if seasons.get(SEASON_ID) != "2025/2026":
        raise RuntimeError(f"season {SEASON_ID} is not 2025/2026: {seasons.get(SEASON_ID)}")
    if phases.get(PHASE_ID) != "Regular Season":
        raise RuntimeError(f"phase {PHASE_ID} is not Regular Season: {phases.get(PHASE_ID)}")


def load_official(client: HttpClient) -> tuple[list[dict], list[dict], list[dict]]:
    teams = client.get_json(f"{API}/teams?season={SEASON_ID}&phase={PHASE_ID}")
    players = client.get_json(f"{API}/player?season={SEASON_ID}&phase={PHASE_ID}")
    games = client.get_json(f"{API}/games?season={SEASON_ID}")
    if not isinstance(teams, list) or len(teams) != 14:
        raise RuntimeError(f"expected 14 NL teams, got {0 if not isinstance(teams, list) else len(teams)}")
    seen = {str(team.get("teamId")) for team in teams}
    missing = [team_id for team_id in TEAMS if team_id not in seen]
    if missing:
        raise RuntimeError(f"official team list missing {missing}")
    if not isinstance(players, list) or len(players) < 400:
        raise RuntimeError("official player list is incomplete")
    regular = [
        game for game in games
        if str(game.get("gameId") or "")[4:8] == REGULAR_COMPETITION
        and game.get("status") == "finished"
        and not game.get("isExhibition")
        and REGULAR_START <= str(game.get("date") or "")[:10] <= REGULAR_END
    ]
    if len(regular) != 364:
        raise RuntimeError(f"expected 364 regular-season games, got {len(regular)}")
    home_counts = defaultdict(int)
    arenas = defaultdict(set)
    for game in regular:
        home_counts[str(game.get("homeTeamId"))] += 1
        arenas[str(game.get("homeTeamId"))].add(game.get("arena"))
    for team_id, meta in TEAMS.items():
        if home_counts[team_id] != 26:
            raise RuntimeError(f"{meta['abbrev']} home games {home_counts[team_id]}")
        if arenas[team_id] != {meta["arena"]}:
            raise RuntimeError(f"{meta['abbrev']} arena mismatch: {arenas[team_id]}")
    return teams, players, games


def parse_ep_markdown(text: str, team_code: str) -> list[dict]:
    rows = []
    for line in text.splitlines():
        if not line.startswith("|"):
            continue
        cells = [cell.strip() for cell in line.strip().strip("|").split("|")]
        if len(cells) < 10:
            continue
        player_cell = cells[3]
        if player_cell in ("Player", "") or player_cell.startswith("Position:"):
            continue
        if cells[0] in ("GOALTENDERS", "DEFENSEMEN", "FORWARDS"):
            continue
        match = re.match(r"^(.*?)\s*\(([^)]+)\)", player_cell)
        if not match:
            continue
        name = re.sub(r'"[CA]"', "", match.group(1)).strip()
        name = re.sub(r"\s+Loan$", "", name).strip()
        born = cells[5]
        if not re.fullmatch(r"\d{4}", born or ""):
            continue
        rows.append(
            {
                "team": team_code,
                "name": name,
                "norm": normalize_name(name),
                "born": int(born),
                "jersey": parse_int(cells[1]),
                "position": match.group(2),
                "weight_lbs": parse_weight_lbs(cells[8]),
                "shoots": shoots_code(cells[9]),
            }
        )
    return rows


def load_ep_rows(client: HttpClient, ep_dir: Path | None) -> list[dict]:
    rows: list[dict] = []
    for meta in TEAMS.values():
        text = None
        if ep_dir:
            for candidate in (ep_dir / f"{meta['ep']}.md", ep_dir / f"{meta['ep']}.html"):
                if candidate.exists():
                    text = candidate.read_text(encoding="utf-8")
                    break
        if text is None:
            text = client.get_text(EP_URLS[meta["ep"]])
        if not text:
            continue
        parsed = parse_ep_markdown(text, meta["code"])
        if len(parsed) < 15:
            raise RuntimeError(f"EliteProspects roster for {meta['code']} parsed only {len(parsed)} rows")
        rows.extend(parsed)
    return rows


class BenchRosterParser(HTMLParser):
    def __init__(self) -> None:
        super().__init__()
        self.rows: list[dict] = []
        self._in_row = False
        self._in_name = False
        self._capture = False
        self._buf = ""
        self._href = ""
        self._cells: list[str] = []
        self._cell = ""
        self._in_cell = False

    def handle_starttag(self, tag, attrs):
        attrs = dict(attrs)
        classes = attrs.get("class", "")
        if tag == "tr" and "team-roster__table-body-container" in classes:
            self._in_row = True
            self._cells = []
            self._href = ""
        if not self._in_row:
            return
        if tag == "td":
            self._in_cell = True
            self._cell = ""
        if tag == "a" and "team-roster__table-link" in classes:
            self._href = attrs.get("href", "")
        if tag == "div" and "team-roster__table-body-item-name" in classes:
            self._in_name = True
            self._buf = ""
        if tag == "span" and self._in_cell:
            self._capture = True

    def handle_endtag(self, tag):
        if tag == "div" and self._in_name:
            self._in_name = False
            self._cell += " " + self._buf.strip()
        if tag == "td" and self._in_cell:
            self._in_cell = False
            self._cells.append(" ".join(self._cell.split()))
        if tag == "tr" and self._in_row:
            self._in_row = False
            if len(self._cells) >= 6 and self._href:
                self.rows.append(
                    {
                        "name": self._cells[0],
                        "position": self._cells[1],
                        "shoots": self._cells[2],
                        "birth": self._cells[5],
                        "href": self._href,
                    }
                )

    def handle_data(self, data):
        if self._in_name:
            self._buf += data
        elif self._in_cell:
            self._cell += data


def parse_bench_birth(value: str) -> str | None:
    text = (value or "").strip()
    for fmt in ("%b %d, %Y", "%B %d, %Y", "%Y-%m-%d"):
        try:
            return datetime.strptime(text, fmt).strftime("%Y-%m-%d")
        except ValueError:
            continue
    return None


def load_benchrates(client: HttpClient) -> dict[tuple[str, str], dict]:
    index: dict[tuple[str, str], dict] = {}
    for meta in TEAMS.values():
        url = f"{BENCH}/club/{meta['bench']}/roster/2025-2026"
        page = client.get_text(url)
        if not page:
            raise RuntimeError(f"Benchrates roster missing for {meta['abbrev']}")
        parser = BenchRosterParser()
        parser.feed(page)
        if len(parser.rows) < 15:
            raise RuntimeError(f"Benchrates roster for {meta['abbrev']} parsed {len(parser.rows)} rows")
        for row in parser.rows:
            birth = parse_bench_birth(row["birth"])
            name = normalize_name(html.unescape(row["name"]))
            if not name or not birth:
                continue
            index[(name, birth)] = {
                "team": meta["code"],
                "position": html.unescape(row["position"]),
                "shoots": shoots_code(row["shoots"]),
                "href": row["href"],
                "weight_lbs": None,
            }
    return index


def parse_bench_stats(page: str) -> dict:
    pos = None
    shoots = None
    match = re.search(
        r'player-info-text">\s*POS\s*</div>\s*<div class="page-header__player-info-value">\s*([^<]+)',
        page,
    )
    if match:
        pos = " ".join(match.group(1).split())
    match = re.search(
        r'player-info-text">\s*SH\s*</div>\s*<div class="page-header__player-info-value">\s*([^<]+)',
        page,
    )
    if match:
        shoots = shoots_code(match.group(1))
    return {"position": pos, "shoots": shoots, "weight_lbs": parse_weight_lbs(page)}


def fill_bench_details(client: HttpClient, bio: dict) -> None:
    if not bio.get("href"):
        return
    href = bio["href"]
    profile = href if href.startswith("http") else BENCH + href
    if not bio.get("weight_lbs") or not bio.get("shoots"):
        page = client.get_text(profile)
        if page:
            if not bio.get("weight_lbs"):
                bio["weight_lbs"] = parse_weight_lbs(page)
            if not bio.get("shoots"):
                match = re.search(r"shoots\s*-\s*(Left|Right)", page, re.I)
                if match:
                    bio["shoots"] = shoots_code(match.group(1))
    if specific_forward_position(bio.get("position") or "") and bio.get("shoots") and bio.get("weight_lbs"):
        return
    stats_url = profile.replace("/profile", "/stats")
    page = client.get_text(stats_url)
    if not page:
        return
    stats = parse_bench_stats(page)
    if stats.get("position") and (
        not bio.get("position") or not specific_forward_position(bio.get("position") or "")
    ):
        bio["position"] = stats["position"]
    if not bio.get("shoots") and stats.get("shoots"):
        bio["shoots"] = stats["shoots"]
    if not bio.get("weight_lbs") and stats.get("weight_lbs"):
        bio["weight_lbs"] = stats["weight_lbs"]


def index_ep(rows: list[dict]) -> dict[tuple[str, int], list[dict]]:
    index: dict[tuple[str, int], list[dict]] = defaultdict(list)
    for row in rows:
        index[(row["norm"], row["born"])].append(row)
    return index


def lookup_name(name: str, birth: str) -> str:
    alias = NAME_ALIASES.get((normalize_name(name), birth[:10]))
    return alias or name


def pick_ep(index: dict, name: str, birth: str, team_code: str) -> dict | None:
    year = int(birth[:4]) if birth and len(birth) >= 4 else None
    if year is None:
        return None
    matches = index.get((normalize_name(lookup_name(name, birth)), year)) or []
    if not matches:
        return None
    team_matches = [row for row in matches if row["team"] == team_code]
    pool = team_matches or matches
    if len({(row["shoots"], row["position"], row["weight_lbs"], row["jersey"]) for row in pool}) > 1 and not team_matches:
        # Same name and birth year on two clubs: keep the bio only when the rows agree.
        shoots = {row["shoots"] for row in pool}
        if len(shoots) > 1:
            return None
    chosen = dict(pool[0])
    if team_matches:
        chosen = dict(team_matches[0])
    return chosen


class SihfLineupParser(HTMLParser):
    def __init__(self) -> None:
        super().__init__()
        self.players: list[dict] = []
        self._title = ""
        self._in_title = False
        self._title_buf = ""
        self._in_first = False
        self._in_last = False
        self._first = ""
        self._last = ""
        self._team = ""

    def handle_starttag(self, tag, attrs):
        attrs = dict(attrs)
        classes = attrs.get("class", "")
        if tag == "h3" and "c-lineup-group__title" in classes:
            self._in_title = True
            self._title_buf = ""
        src = attrs.get("data-src", "")
        if tag == "img" and "/images/player/" in src:
            match = re.search(r"/images/player/(\d+)-", src)
            if match:
                self._team = match.group(1)
        if tag == "span" and "c-lineup-player__first-name" in classes:
            self._in_first = True
            self._first = ""
        if tag == "span" and "c-lineup-player__last-name" in classes:
            self._in_last = True
            self._last = ""

    def handle_endtag(self, tag):
        if tag == "h3" and self._in_title:
            self._in_title = False
            self._title = html.unescape(self._title_buf).strip()
        if tag == "span" and self._in_first:
            self._in_first = False
        if tag == "span" and self._in_last:
            self._in_last = False
            if self._title and self._last and self._team:
                self.players.append(
                    {
                        "team": self._team,
                        "name": f"{self._first.strip()} {self._last.strip()}".strip(),
                        "position": SIHF_POSITION.get(self._title),
                    }
                )

    def handle_data(self, data):
        if self._in_title:
            self._title_buf += data
        if self._in_first:
            self._first += data
        if self._in_last:
            self._last += data


def regular_season_games(games: list[dict]) -> list[dict]:
    rows = [
        game for game in games
        if str(game.get("gameId") or "")[4:8] == REGULAR_COMPETITION
        and game.get("status") == "finished"
        and not game.get("isExhibition")
        and REGULAR_START <= str(game.get("date") or "")[:10] <= REGULAR_END
    ]
    rows.sort(key=lambda game: str(game.get("date") or ""))
    return rows


def load_boxscore_jerseys(client: HttpClient, games: list[dict]) -> dict[tuple[str, str], int]:
    last: dict[tuple[str, str], int] = {}
    for game in regular_season_games(games):
        detail = client.get_json(f"{API}/games/{game['gameId']}")
        for side, team_key in (("lineupHome", "homeTeamId"), ("lineupAway", "awayTeamId")):
            team_id = str(game.get(team_key) or "")
            for line in detail.get(side) or []:
                for player in line.get("players") or []:
                    player_id = str(player.get("playerId") or "")
                    jersey = parse_int(player.get("number"))
                    if player_id and team_id and jersey:
                        last[(player_id, team_id)] = jersey
    return last


def load_sihf_positions(
    client: HttpClient, games: list[dict], sihf_dir: Path | None
) -> dict[tuple[str, str], Counter]:
    index: dict[tuple[str, str], Counter] = defaultdict(Counter)
    parsed = 0
    for game in regular_season_games(games):
        game_id = str(game["gameId"])
        text = None
        if sihf_dir:
            candidate = sihf_dir / f"{game_id}.html"
            if candidate.exists():
                text = candidate.read_text(encoding="utf-8")
        if text is None:
            text = client.get_text(f"{SIHF_LINEUP}/{game_id}")
        if not text:
            raise RuntimeError(f"SIHF lineup missing for game {game_id}")
        parser = SihfLineupParser()
        parser.feed(text)
        if len(parser.players) < 20:
            raise RuntimeError(f"SIHF lineup for game {game_id} parsed {len(parser.players)} players")
        parsed += 1
        for player in parser.players:
            if not player.get("position"):
                continue
            index[(player["team"], normalize_name(player["name"]))][player["position"]] += 1
    if parsed != 364:
        raise RuntimeError(f"expected 364 SIHF regular-season lineups, parsed {parsed}")
    return index


def strict_majority(counts: Counter, allowed: set[str]) -> str | None:
    filtered = Counter({key: value for key, value in counts.items() if key in allowed})
    if not filtered:
        return None
    ranked = filtered.most_common()
    if len(ranked) > 1 and ranked[0][1] == ranked[1][1]:
        return None
    return ranked[0][0]


def boxscore_jersey(client: HttpClient, games: list[dict], player_id: str, team_id: str) -> int | None:
    ordered = []
    for game in games:
        if game.get("status") != "finished" or game.get("isExhibition"):
            continue
        if str(game.get("homeTeamId")) != team_id and str(game.get("awayTeamId")) != team_id:
            continue
        competition = str(game.get("gameId") or "")[4:8]
        date = str(game.get("date") or "")[:10]
        regular = competition == REGULAR_COMPETITION and REGULAR_START <= date <= REGULAR_END
        ordered.append((0 if regular else 1, date, game["gameId"]))
    ordered.sort()
    found: list[int] = []
    for _, _, game_id in ordered:
        detail = client.get_json(f"{API}/games/{game_id}")
        for side in ("lineupHome", "lineupAway"):
            for line in detail.get(side) or []:
                for player in line.get("players") or []:
                    if str(player.get("playerId")) != player_id:
                        continue
                    jersey = parse_int(player.get("number"))
                    if jersey:
                        found.append(jersey)
        if found:
            break
    if not found:
        return None
    return found[0]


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


def official_stats(row: dict, goalie: bool) -> dict:
    stats = empty_stats()
    stats["games_played"] = int(row.get("gp") or 0)
    stats["pim"] = int(row.get("pim") or 0)
    if goalie:
        stats["wins"] = int(row.get("gw") or 0)
        stats["losses"] = int(row.get("gl") or 0)
        stats["shutouts"] = int(row.get("so") or 0)
        mip = int(row.get("mip") or 0)
        ga = int(row.get("ga") or 0)
        sa = int(row.get("sa") or 0)
        svs = int(row.get("svs") or 0)
        if mip > 0:
            stats["gaa"] = round(ga * 6000 / mip, 2)
        else:
            stats["gaa"] = float(row.get("gaPerGame") or 0.0)
        save = row.get("savePercentage")
        if save not in (None, ""):
            number = float(save)
            stats["save_pct"] = round(number / 100.0 if number > 1.0 else number, 4)
        elif sa:
            stats["save_pct"] = round(svs / sa, 4)
    else:
        stats["goals"] = int(row.get("g") or 0)
        stats["assists"] = int(row.get("assists") or 0)
        stats["points"] = int(row.get("points") or 0)
        stats["plus_minus"] = int(row.get("plusMinus") or 0)
        stats["shots"] = int(row.get("sog") or 0)
    return stats


def build_player(
    row: dict, ep_index, bench_index, client, games, skipped, unverified, jersey_index, sihf_index
) -> dict | None:
    team_id = str(row.get("teamId") or "")
    meta = TEAMS.get(team_id)
    if not meta:
        skipped.append(f"{row.get('playerId')}: unknown team {team_id}")
        return None
    first = str(row.get("firstName") or "").strip()
    last = str(row.get("lastName") or "").strip()
    full_name = f"{first} {last}".strip()
    birth = str(row.get("birth") or "")[:10]
    if not full_name or not birth:
        skipped.append(f"{meta['abbrev']} {full_name or row.get('playerId')}: missing official name or birth date")
        return None

    official_pos = str(row.get("position") or "")
    sihf = sihf_index.get((team_id, normalize_name(full_name))) or Counter()
    sihf_defense = strict_majority(sihf, {"LD", "RD"})
    sihf_forward = strict_majority(sihf, {"LW", "C", "RW"})
    goalie = official_pos == "goalkeeper" or (official_pos in ("", "0") and bool(sihf.get("G")))
    defender = official_pos == "defender"
    if official_pos != "goalkeeper" and sihf_defense and not sihf_forward:
        defender = True
    ep = pick_ep(ep_index, full_name, birth, meta["code"])
    bench = bench_index.get((normalize_name(full_name), birth))
    if bench:
        fill_bench_details(client, bench)

    shoots = None
    if ep and ep.get("shoots") in ("L", "R"):
        shoots = ep["shoots"]
    elif bench and bench.get("shoots") in ("L", "R"):
        shoots = bench["shoots"]
    player_id = str(row.get("playerId") or "")
    if player_id in MANUAL_HANDEDNESS:
        shoots = MANUAL_HANDEDNESS[player_id]
    handedness_fallback = False
    if shoots not in ("L", "R"):
        shoots = "L"
        handedness_fallback = True

    jersey = jersey_index.get((str(row.get("playerId")), team_id))
    jersey_source = "boxscore"
    if jersey is None:
        jersey = parse_int(row.get("number"))
        jersey_source = "official"
    if jersey is None and ep and ep.get("jersey") and ep.get("team") == meta["code"]:
        jersey = ep["jersey"]
        jersey_source = "eliteprospects"
    if jersey is None:
        jersey = boxscore_jersey(client, games, str(row.get("playerId")), team_id)
        if jersey:
            jersey_source = "boxscore"
    if jersey is None and player_id in MANUAL_JERSEY:
        jersey = MANUAL_JERSEY[player_id]
        jersey_source = "manual"
    if jersey is None:
        skipped.append(f"{meta['abbrev']} {full_name}: no verified 2025-26 jersey")
        unverified.append(
            {
                "team": meta["abbrev"],
                "name": full_name,
                "jersey": None,
                "position": "G" if goalie else ("D" if defender else "F"),
                "needs": "jersey",
                "included": False,
                "notes": f"{int(row.get('gp') or 0)} regular-season games; official number missing",
            }
        )
        return None

    if player_id in MANUAL_POSITION:
        position = MANUAL_POSITION[player_id]
        goalie = position == "G"
        defender = position in ("LD", "RD")
    elif goalie:
        position = "G"
    elif defender:
        position = sihf_defense or defense_position(shoots)
    else:
        position = None
        if ep:
            position = specific_forward_position(ep.get("position") or "")
        if not position and bench:
            position = specific_forward_position(bench.get("position") or "")
        if not position:
            position = sihf_forward
        if not position:
            skipped.append(f"{meta['abbrev']} {full_name}: no verified specific forward position")
            unverified.append(
                {
                    "team": meta["abbrev"],
                    "name": full_name,
                    "jersey": jersey,
                    "position": "F",
                    "needs": "position",
                    "included": False,
                    "notes": (
                        "sources list only a generic forward/wing label"
                        + (
                            f"; SIHF lineup split {dict(sihf)}"
                            if sihf
                            else "; no 2025-26 SIHF regular-season lineup"
                        )
                    ),
                }
            )
            return None

    weight = None
    if ep and ep.get("weight_lbs"):
        weight = ep["weight_lbs"]
    elif bench:
        weight = bench.get("weight_lbs")

    player = {
        "id": f"{meta['id']}-{row['playerId']}",
        "nl_player_id": str(row["playerId"]),
        "full_name": full_name,
        "jersey_number": int(jersey),
        "position": position,
        "handedness": shoots,
        "stats": official_stats(row, goalie),
    }
    if weight:
        player["weight_lbs"] = int(weight)
    if handedness_fallback:
        unverified.append(
            {
                "team": meta["abbrev"],
                "name": full_name,
                "jersey": int(jersey),
                "position": position,
                "needs": "handedness",
                "included": True,
                "notes": "included with Left-handed fallback",
            }
        )
    player["_team_id"] = team_id
    player["_jersey_source"] = jersey_source
    return player


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument(
        "--out",
        default=str(Path(__file__).resolve().parents[1] / "data" / "leagues" / "nl_2025_26.json"),
    )
    parser.add_argument("--cache-dir", default="/tmp/nhl94_nl_api_cache")
    parser.add_argument(
        "--ep-dir",
        default="",
        help="Optional directory of EliteProspects 2025-26 roster markdown/HTML files",
    )
    parser.add_argument(
        "--sihf-dir",
        default="",
        help="Optional directory of SIHF 2025-26 regular-season lineup HTML files named <gameId>.html",
    )
    args = parser.parse_args()

    client = HttpClient(Path(args.cache_dir))
    verify_season(client)
    _, players, games = load_official(client)

    ep_dir = Path(args.ep_dir) if args.ep_dir else None
    print("loading EliteProspects 2025-26 roster bios...", file=sys.stderr)
    ep_rows = load_ep_rows(client, ep_dir)
    if len(ep_rows) < 300:
        raise RuntimeError(
            "EliteProspects 2025-26 rosters were not available. Pass --ep-dir with the "
            "season roster tables, or retry when the pages can be fetched."
        )
    ep_index = index_ep(ep_rows)

    print("loading Benchrates 2025-26 club rosters...", file=sys.stderr)
    bench_index = load_benchrates(client)

    print("loading 2025-26 regular-season boxscore jerseys...", file=sys.stderr)
    jersey_index = load_boxscore_jerseys(client, games)
    print("loading SIHF 2025-26 regular-season lineup positions...", file=sys.stderr)
    sihf_dir = Path(args.sihf_dir) if args.sihf_dir else None
    sihf_index = load_sihf_positions(client, games, sihf_dir)

    skipped: list[str] = []
    unverified: list[dict] = []
    by_team: dict[str, list[dict]] = {team_id: [] for team_id in TEAMS}
    for row in players:
        built = build_player(
            row, ep_index, bench_index, client, games, skipped, unverified, jersey_index, sihf_index
        )
        if built:
            by_team[built.pop("_team_id")].append(built)

    teams = []
    for team_id, meta in TEAMS.items():
        roster = by_team[team_id]
        roster.sort(key=lambda p: (p["position"] != "G", p["full_name"], p["id"]))
        if not any(p["position"] == "G" for p in roster):
            raise RuntimeError(f"{meta['abbrev']} has no verified goalie")
        if len(roster) < 6:
            raise RuntimeError(f"{meta['abbrev']} has only {len(roster)} verified players")
        if len(roster) > 80:
            raise RuntimeError(f"{meta['abbrev']} has {len(roster)} players, over the JSON roster cap")
        for player in roster:
            player.pop("_jersey_source", None)
        teams.append(
            {
                "id": meta["id"],
                "league_id": "nl",
                "city": meta["city"],
                "name": meta["name"],
                "abbrev": meta["abbrev"],
                "arena": meta["arena"],
                "home_color": meta["home"],
                "away_color": meta["away"],
                "players": roster,
            }
        )

    world = {
        "season": SEASON_LABEL,
        "comment": (
            "Official 2025-2026 National League import. Club membership and "
            "regular-season stats come from nationalleague.ch season 2026 phase 4940. "
            "A player who dressed takes the sweater from that club's last 2025-26 "
            "regular-season boxscore. Handedness, specific position, and weight come "
            "from EliteProspects 2025-26 season rosters, then Benchrates when name and "
            "birth date match. A forward listed only as F takes LW/C/RW from SIHF "
            "2025-26 regular-season lineups when one position has a strict majority. "
            "Missing handedness is kept with Left (L) and listed in "
            "docs/UNVERIFIED_PLAYERS.md. Full season rosters are kept here; the NHL '94 "
            "encoder selects a match-ready 26-man subset."
        ),
        "source": {
            "metadata": f"{API}/content/metadata",
            "teams": f"{API}/teams?season={SEASON_ID}&phase={PHASE_ID}",
            "players": f"{API}/player?season={SEASON_ID}&phase={PHASE_ID}",
            "games": f"{API}/games?season={SEASON_ID}",
            "boxscore": f"{API}/games/<gameId>",
            "bios": "EliteProspects 2025-2026 NL team rosters; Benchrates 2025-2026 club rosters",
            "lineups": "https://www.sihf.ch/de/game-center/game/aufstellung/<gameId>",
            "jerseys": "https://www.watson.ch/sport/ev-zug/792665769-national-league-2025-26-so-sehen-die-trikots-von-zsc-hcd-scb-etc-aus",
        },
        "leagues": [
            {
                "id": "nl",
                "name": "National League",
                "short_name": "NL",
                "country": "Switzerland",
                "pyramid_id": "switzerland",
                "tier": 1,
                "relegates_to": "swiss_league",
                "rink_standard": "iihf",
                "rules": {
                    "notes": "2025-2026 National League. Bottom club can relegate to the Swiss League."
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
    if fallbacks:
        print("handedness fallbacks (Left L):", file=sys.stderr)
        for row in fallbacks:
            print(
                f"  {row['team']} {row['name']} #{row['jersey']} {row['position']}",
                file=sys.stderr,
            )
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
