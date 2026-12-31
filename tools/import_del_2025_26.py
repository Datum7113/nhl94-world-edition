#!/usr/bin/env python3
"""Import verified 2025-2026 PENNY DEL rosters and stats.

Club membership, jerseys, and regular-season stats come from the official
penny-del.org 2025-26 Hauptrunde pages. Handedness and weight come from the
official player bios when the bio is complete. An incomplete bio (blank
Position and 0 kg) is not treated as a handedness source. Specific forward
slots, and handedness or weight when the official bio is incomplete, come
from EliteProspects 2025-26 season rosters. Those pages block automated
fetches, so pass --ep-dir with the saved roster tables.

Official DEL positions are only Stürmer / Verteidiger / Torhüter. A dual
listing such as C/LW or W/C uses the first specific C/LW/RW token. A forward
listed only as F or W keeps a place on the roster: a high faceoff count
becomes C, otherwise the player takes the forward slot the club needs most.
The maintainer accepted those stored forward slots and the Left handedness calls
below. A later refresh keeps those calls and does not list them again.
Missing handedness keeps the player with Left (L) and is listed for manual
review. Jersey numbers and stats are never invented.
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
SITE = "https://www.penny-del.org"
BASIS_URL = f"{SITE}/statistik/saison-2025-26/hauptrunde/playerstats/basis"
SHOTS_URL = f"{SITE}/statistik/saison-2025-26/hauptrunde/playerstats/schuesse"
GOALIE_URL = f"{SITE}/statistik/saison-2025-26/hauptrunde/goaliestats/basis"
BIO_URL = f"{SITE}/statistik/spielerdetails/hauptrunde-2526/{{slug}}/details"

# the maintainer's 2025-26 manual verifications. All five shoot or catch Left.
MANUAL_HANDEDNESS = {
    "mathis_loewe-3539": "L",  # Mathis Löwe, BHV
    "dominik_klein-4175": "L",  # Dominik Klein, KEC
    "max_ziergiebel-4151": "L",  # Max Ziergiebel, KEC
    "thor_scheida-4177": "L",  # Thor Scheida, KEC
    "gianluca_baeuml-4178": "L",  # Gianluca Bäuml, SWW
}
# The maintainer approved these stored forward slots as-is.
ACCEPTED_POSITION = {
    "enrico_henriquez-morales-1657": "C",
    "christian_hanke-1998": "LW",
    "sebastian_zwickl-3592": "LW",
    "luca_tosto-1773": "LW",
    "markus_vikingstad-1796": "C",
    "fabian_herrmann-3405": "RW",
    "justin_buesing-2132": "RW",
    "ricardo_hendreschke-2095": "RW",
    "matthias_pischoff-2853": "LW",
    "connor_korte-2586": "C",
    "karl_gaertner-3828": "RW",
    "markus_schweiger-2473": "LW",
    "timo_kose-3580": "LW",
    "sebastian_cimmerman-1628": "LW",
    "philipp_krauss-1896": "C",
    "nicolas_schindler-2202": "RW",
    "daniel_neumann-2193": "C",
    "daniel_geiger-3528": "LW",
    "bence_farkas-3586": "LW",
    "noel_saffran-2510": "LW",
    "max_ziergiebel-4151": "LW",
    "tobin_brandt-4176": "LW",
    "marco_muenzenberger-3106": "LW",
    "maximilian_heim-2125": "RW",
    "yannick_proske-1674": "RW",
    "philipp_krening-2133": "RW",
    "nikolaus_heigl-2801": "C",
    "thomas_heigl-1863": "RW",
    "jake_ustorf-1313": "RW",
    "josef_eham-2020": "C",
    "timo_bakos-3577": "C",
    "luis_UEffing-1804": "RW",
    "alexander_karachun-527": "RW",
    "phil_hungerecker-1075": "LW",
    "boaz_bassen-1382": "C",
    "haakon_haenelt-1684": "RW",
    "philip_feist-1850": "RW",
    "elis_hede-2174": "LW",
    "danjo_leonhardt-1901": "C",
    "simon_seidl-3072": "RW",
    "tobias_schwarz-3073": "LW",
    "julian_chrobot-1653": "C",
    "timo_ruckdaeschel-2198": "LW",
    "julius_ramoser-3128": "C",
    "lucas_dumont-909": "LW",
    "robin_veber-3122": "LW",
    "til_raab-3553": "LW",
}

# Official 2025-26 club identities. Logo ids are the team_* files on the
# Hauptrunde stats pages. Abbreviations are the official 3-letter DEL codes.
# Home / away / accent RGB values are the club primary, secondary, and accent.
TEAMS = {
    "13": {
        "id": "augsburg", "city": "Augsburg", "name": "Augsburger Panther",
        "abbrev": "AEV", "arena": "Curt-Frenzel-Stadion",
        "home": [227, 12, 23], "away": [51, 84, 58], "accent": [255, 255, 255],
        "ep": "augsburg",
    },
    "3": {
        "id": "berlin", "city": "Berlin", "name": "Eisbären Berlin",
        "abbrev": "EBB", "arena": "Uber Arena",
        "home": [0, 51, 102], "away": [255, 255, 255], "accent": [153, 0, 51],
        "ep": "berlin",
    },
    "9": {
        "id": "bremerhaven", "city": "Bremerhaven", "name": "Pinguins Bremerhaven",
        "abbrev": "BHV", "arena": "Eisarena Bremerhaven",
        "home": [0, 0, 0], "away": [237, 28, 36], "accent": [255, 255, 255],
        "ep": "bremerhaven",
    },
    "62": {
        "id": "dresden", "city": "Dresden", "name": "Dresdner Eislöwen",
        "abbrev": "DRE", "arena": "Joynext Arena",
        "home": [8, 40, 83], "away": [255, 255, 255], "accent": [0, 160, 227],
        "ep": "dresden",
    },
    "44": {
        "id": "frankfurt", "city": "Frankfurt", "name": "Löwen Frankfurt",
        "abbrev": "FRA", "arena": "Eissporthalle Frankfurt",
        "home": [0, 0, 0], "away": [255, 255, 255], "accent": [242, 82, 42],
        "ep": "frankfurt",
    },
    "1": {
        "id": "ingolstadt", "city": "Ingolstadt", "name": "ERC Ingolstadt",
        "abbrev": "ING", "arena": "Saturn Arena",
        "home": [0, 34, 85], "away": [255, 255, 255], "accent": [9, 156, 218],
        "ep": "ingolstadt",
    },
    "7": {
        "id": "iserlohn", "city": "Iserlohn", "name": "Iserlohn Roosters",
        "abbrev": "IEC", "arena": "Eissporthalle Iserlohn",
        "home": [0, 105, 180], "away": [247, 247, 247], "accent": [101, 70, 14],
        "ep": "iserlohn",
    },
    "11": {
        "id": "koeln", "city": "Köln", "name": "Kölner Haie",
        "abbrev": "KEC", "arena": "Lanxess Arena",
        "home": [227, 6, 19], "away": [255, 255, 255], "accent": [0, 0, 0],
        "ep": "koeln",
    },
    "2": {
        "id": "mannheim", "city": "Mannheim", "name": "Adler Mannheim",
        "abbrev": "MAN", "arena": "SAP Arena",
        "home": [0, 78, 159], "away": [255, 255, 255], "accent": [179, 199, 220],
        "ep": "mannheim",
    },
    "12": {
        "id": "muenchen", "city": "München", "name": "EHC Red Bull München",
        "abbrev": "RBM", "arena": "SAP Garden",
        "home": [0, 26, 75], "away": [255, 255, 255], "accent": [226, 27, 77],
        "ep": "muenchen",
    },
    "14": {
        "id": "nuernberg", "city": "Nürnberg", "name": "Nürnberg Ice Tigers",
        "abbrev": "NIT", "arena": "PSD Bank Nürnberg Arena",
        "home": [235, 25, 35], "away": [10, 24, 60], "accent": [247, 191, 111],
        "ep": "nuernberg",
    },
    "15": {
        "id": "schwenningen", "city": "Villingen-Schwenningen",
        "name": "Schwenninger Wild Wings",
        "abbrev": "SWW", "arena": "Helios Arena",
        "home": [12, 77, 162], "away": [255, 255, 255], "accent": [122, 186, 255],
        "ep": "schwenningen",
    },
    "6": {
        "id": "straubing", "city": "Straubing", "name": "Straubing Tigers",
        "abbrev": "STR", "arena": "Eisstadion am Pulverturm",
        "home": [99, 134, 204], "away": [255, 255, 255], "accent": [208, 0, 30],
        "ep": "straubing",
    },
    "8": {
        "id": "wolfsburg", "city": "Wolfsburg", "name": "Grizzlys Wolfsburg",
        "abbrev": "WOB", "arena": "Eis Arena Wolfsburg",
        "home": [236, 100, 0], "away": [0, 0, 0], "accent": [248, 249, 250],
        "ep": "wolfsburg",
    },
}

# Official "Last, First" spellings that differ from the EliteProspects name.
NAME_ALIASES = {
    "philip rosa preto": "philipp preto",
}


class HttpClient:
    def __init__(self, cache_dir: Path, pause_s: float = 0.05) -> None:
        self.cache_dir = cache_dir
        self.pause_s = pause_s
        self.cache_dir.mkdir(parents=True, exist_ok=True)

    def get_cached(self, url: str, filename: str) -> str:
        path = self.cache_dir / filename
        if path.exists():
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
                with urllib.request.urlopen(req, timeout=40) as response:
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
    # Strip apostrophes before NFKD: U+00B4 decomposes to space + combining acute.
    for mark in ("'", "’", "´", "`", "ʼ", "ʹ", "."):
        text = text.replace(mark, "")
    text = unicodedata.normalize("NFKD", text)
    text = "".join(ch for ch in text if not unicodedata.combining(ch))
    text = text.replace("-", " ")
    return " ".join(text.casefold().split())


def parse_int(value) -> int | None:
    if value in (None, "", "-"):
        return None
    text = str(value).strip().replace(".", "").replace(" ", "")
    if not re.fullmatch(r"-?\d+", text):
        return None
    return int(text)


def parse_float(value) -> float | None:
    if value in (None, "", "-", "-/-"):
        return None
    text = str(value).strip().replace("%", "").replace(" ", "").replace(",", ".")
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


def ep_weight_lbs(value: str) -> int | None:
    if value in (None, "", "-"):
        return None
    match = re.search(r"(\d+)", str(value))
    if not match:
        return None
    pounds = int(match.group(1))
    return pounds if 100 <= pounds <= 300 else None


def shoots_code(value: str) -> str | None:
    text = (value or "").strip().upper()
    if text in ("L", "LEFT"):
        return "L"
    if text in ("R", "RIGHT"):
        return "R"
    return None


def official_name(raw: str) -> str:
    if "," not in raw:
        return raw.strip()
    last, first = raw.split(",", 1)
    return f"{first.strip()} {last.strip()}".strip()


def faceoff_attempts(value: str) -> int:
    match = re.search(r"/\s*(\d+)", value or "")
    return int(match.group(1)) if match else 0


def team_logo_id(block: str) -> str | None:
    match = re.search(r"team_(\d+)", block)
    return match.group(1) if match else None


def parse_stat_rows(page: str) -> list[dict]:
    rows = []
    for match in re.finditer(r"<tr\b[^>]*>(.*?)</tr>", page, re.S):
        block = match.group(1)
        link = re.search(
            r"spielerdetails/hauptrunde-2526/([^/\"']+)/details", block
        )
        if not link:
            continue
        cells = [strip_tags(cell) for cell in re.findall(r"<td[^>]*>(.*?)</td>", block, re.S)]
        logo = team_logo_id(block)
        if logo not in TEAMS or len(cells) < 7:
            raise RuntimeError(f"unparsed stats row for {link.group(1)}")
        rows.append({"slug": link.group(1), "logo": logo, "cells": cells})
    return rows


def bio_field(page: str, label: str) -> str:
    match = re.search(
        rf'list-info__label">{re.escape(label)}</div>\s*<div class="list-info__value">(.*?)</div>',
        page,
        re.S,
    )
    return strip_tags(match.group(1)) if match else ""


def parse_ep_markdown(text: str, team_id: str) -> list[dict]:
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
        name = re.sub(r'"\s*[CA]\s*"', "", match.group(1)).strip()
        name = re.sub(r"\s+Loan$", "", name).strip()
        born = cells[5]
        if not re.fullmatch(r"\d{4}", born or ""):
            continue
        jersey_text = cells[1].lstrip("#").strip()
        rows.append(
            {
                "team": team_id,
                "name": name,
                "norm": normalize_name(name),
                "jersey": int(jersey_text) if jersey_text.isdigit() else None,
                "position": match.group(2),
                "weight_lbs": ep_weight_lbs(cells[8]),
                "shoots": shoots_code(cells[9]),
            }
        )
    return rows


def load_ep_rows(ep_dir: Path) -> dict[str, list[dict]]:
    by_team: dict[str, list[dict]] = {}
    for meta in TEAMS.values():
        path = ep_dir / f"{meta['ep']}.md"
        if not path.exists():
            raise RuntimeError(f"missing EliteProspects roster {path}")
        parsed = parse_ep_markdown(path.read_text(encoding="utf-8"), meta["id"])
        if len(parsed) < 15:
            raise RuntimeError(f"EliteProspects roster for {meta['abbrev']} parsed only {len(parsed)} rows")
        by_team[meta["id"]] = parsed
    return by_team


def match_ep(player: dict, roster: list[dict]) -> dict | None:
    norm = NAME_ALIASES.get(player["norm"], player["norm"])
    hits = [row for row in roster if row["norm"] == norm]
    if len(hits) == 1:
        return hits[0]
    last = norm.split()[-1] if norm else ""
    hits = [
        row for row in roster
        if row["jersey"] == player["jersey"] and last and last in row["norm"].split()
    ]
    if len(hits) == 1:
        return hits[0]
    hits = [row for row in roster if last and last == (row["norm"].split()[-1] if row["norm"] else "")]
    if len(hits) == 1:
        return hits[0]
    return None


def position_tokens(raw: str) -> list[str]:
    parts = re.split(r"[/|,]", (raw or "").upper())
    tokens = []
    for part in parts:
        token = re.sub(r"[^A-Z]", "", part)
        if token:
            tokens.append(token)
    return tokens


def specific_forward(raw: str) -> str | None:
    tokens = position_tokens(raw)
    if not tokens:
        return None
    if tokens[0] in ("C", "LW", "RW"):
        return tokens[0]
    # W/C, F/C, and D/C still name a specific forward slot after the generic token.
    if tokens[0] in ("W", "F", "D"):
        for token in tokens[1:]:
            if token in ("C", "LW", "RW"):
                return token
    return None


def defense_slot(shoots: str) -> str:
    return "LD" if shoots == "L" else "RD"


def choose_forward_slot(kind: str, attempts: int, counts: Counter) -> str:
    if attempts >= 80:
        return "C"
    choices = ("LW", "RW") if kind == "W" else ("LW", "C", "RW")
    return min(choices, key=lambda slot: (counts[slot], choices.index(slot)))


def build_skater_stats(row: dict, shots: int) -> dict:
    return {
        "season": SEASON_LABEL,
        "games_played": row["gp"],
        "goals": row["goals"],
        "assists": row["assists"],
        "points": row["points"],
        "plus_minus": row["plus_minus"],
        "pim": row["pim"],
        "shots": shots,
        "wins": 0,
        "losses": 0,
        "shutouts": 0,
        "gaa": 0.0,
        "save_pct": 0.0,
    }


def build_goalie_stats(row: dict, goalie: dict | None) -> dict:
    source = goalie or {}
    save_pct = source.get("save_pct")
    return {
        "season": SEASON_LABEL,
        "games_played": row["gp"],
        "goals": 0,
        "assists": 0,
        "points": 0,
        "plus_minus": 0,
        "pim": 0,
        "shots": 0,
        "wins": source.get("wins", 0),
        "losses": source.get("losses", 0),
        "shutouts": source.get("shutouts", 0),
        "gaa": source.get("gaa", 0.0),
        "save_pct": 0.0 if save_pct is None else save_pct,
    }


def load_goalie_stats(page: str) -> dict[str, dict]:
    by_slug: dict[str, list[dict]] = defaultdict(list)
    for row in parse_stat_rows(page):
        cells = row["cells"]
        if len(cells) < 15:
            raise RuntimeError(f"goalie row too short for {row['slug']}")
        save = parse_float(cells[14])
        by_slug[row["slug"]].append(
            {
                "logo": row["logo"],
                "gp": parse_int(cells[6]) or 0,
                "wins": parse_int(cells[8]) or 0,
                "losses": parse_int(cells[9]) or 0,
                "shutouts": parse_int(cells[10]) or 0,
                "gaa": parse_float(cells[12]) or 0.0,
                "save_pct": 0.0 if save is None else round(save / 100.0, 4),
            }
        )
    chosen = {}
    for slug, rows in by_slug.items():
        played = [row for row in rows if row["gp"] > 0]
        chosen[slug] = played[0] if played else rows[0]
    return chosen


def load_shots(page: str) -> dict[str, int]:
    shots = {}
    for row in parse_stat_rows(page):
        cells = row["cells"]
        if len(cells) < 7:
            raise RuntimeError(f"shots row too short for {row['slug']}")
        shots[row["slug"]] = parse_int(cells[6]) or 0
    return shots


def load_basis(page: str) -> list[dict]:
    players = []
    for row in parse_stat_rows(page):
        cells = row["cells"]
        if len(cells) < 15:
            raise RuntimeError(f"basis row too short for {row['slug']}")
        jersey = parse_int(cells[2])
        if jersey is None or jersey < 0 or jersey > 99:
            raise RuntimeError(f"{row['slug']} has no 2025-26 jersey")
        name = official_name(cells[3])
        players.append(
            {
                "slug": row["slug"],
                "logo": row["logo"],
                "jersey": jersey,
                "name": name,
                "norm": normalize_name(name),
                "pos": cells[5],
                "gp": parse_int(cells[6]) or 0,
                "goals": parse_int(cells[7]) or 0,
                "assists": parse_int(cells[8]) or 0,
                "points": parse_int(cells[9]) or 0,
                "pim": parse_int(cells[10]) or 0,
                "plus_minus": parse_int(cells[13]) or 0,
                "fo_attempts": faceoff_attempts(cells[14]),
            }
        )
    return players


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--cache-dir", default="/tmp/nhl94_del_cache")
    parser.add_argument("--ep-dir", default="/tmp/nhl94_del_cache/ep")
    parser.add_argument("--out", default="data/leagues/del_2025_26.json")
    args = parser.parse_args()

    client = HttpClient(Path(args.cache_dir))
    basis = load_basis(client.get_cached(BASIS_URL, "playerstats_basis.html"))
    shots = load_shots(client.get_cached(SHOTS_URL, "shots.html"))
    goalies = load_goalie_stats(client.get_cached(GOALIE_URL, "goaliestats.html"))
    ep_rows = load_ep_rows(Path(args.ep_dir))

    if len(basis) != 415:
        raise RuntimeError(f"expected 415 official 2025-26 DEL players, got {len(basis)}")
    if len({row["slug"] for row in basis}) != 415:
        raise RuntimeError("official DEL player list has duplicate ids")
    logos = {row["logo"] for row in basis}
    if logos != set(TEAMS):
        raise RuntimeError(f"official team logos mismatch: {sorted(logos)}")

    bios = {}
    for row in basis:
        page = client.get_cached(BIO_URL.format(slug=row["slug"]), f"players/{row['slug']}.html")
        position = bio_field(page, "Position")
        weight = bio_field(page, "Gewicht")
        shoots = shoots_code(bio_field(page, "Schusseite"))
        complete = bool(position) and kg_to_lbs(weight) is not None
        bios[row["slug"]] = {
            "position": position,
            "weight_lbs": kg_to_lbs(weight),
            "shoots": shoots if complete else None,
            "complete": complete,
        }

    unverified = []
    teams_out = []
    for logo, meta in TEAMS.items():
        club = [row for row in basis if row["logo"] == logo]
        jerseys = [row["jersey"] for row in club]
        if len(jerseys) != len(set(jerseys)):
            raise RuntimeError(f"{meta['abbrev']} has duplicate 2025-26 jerseys")
        prepared = []
        for row in club:
            bio = bios[row["slug"]]
            ep = match_ep(row, ep_rows[meta["id"]])
            shoots = bio["shoots"]
            if shoots is None and ep and ep["shoots"]:
                shoots = ep["shoots"]
            fallback = False
            if row["slug"] in MANUAL_HANDEDNESS:
                shoots = MANUAL_HANDEDNESS[row["slug"]]
            elif shoots is None:
                shoots = "L"
                fallback = True
            weight = bio["weight_lbs"]
            if weight is None and ep:
                weight = ep["weight_lbs"]
            role = row["pos"]
            if role not in ("S", "V", "T"):
                raise RuntimeError(f"{row['name']} has unknown official position {role}")
            ep_pos = ep["position"] if ep else ""
            specific = specific_forward(ep_pos) if role == "S" else None
            ambiguous = None
            if role == "S" and specific is None:
                tokens = position_tokens(ep_pos)
                ambiguous = "W" if tokens and tokens[0] == "W" else "F"
            prepared.append(
                {
                    "row": row,
                    "shoots": shoots,
                    "fallback": fallback,
                    "weight": weight,
                    "role": role,
                    "specific": specific,
                    "ambiguous": ambiguous,
                    "ep_pos": ep_pos or "unlisted",
                }
            )

        counts = Counter(
            item["specific"] for item in prepared if item["specific"] in ("LW", "C", "RW")
        )
        ambiguous_items = [item for item in prepared if item["ambiguous"]]
        ambiguous_items.sort(key=lambda item: (-item["row"]["gp"], item["row"]["name"]))
        for item in ambiguous_items:
            accepted = ACCEPTED_POSITION.get(item["row"]["slug"])
            slot = accepted or choose_forward_slot(
                item["ambiguous"], item["row"]["fo_attempts"], counts
            )
            item["specific"] = slot
            item["accepted"] = accepted is not None
            counts[slot] += 1

        players = []
        for item in prepared:
            row = item["row"]
            if item["role"] == "T":
                position = "G"
            elif item["role"] == "V":
                position = defense_slot(item["shoots"])
            else:
                position = item["specific"]
            if position is None:
                raise RuntimeError(f"{row['name']} has no position")
            player_id = row["slug"].rsplit("-", 1)[-1]
            player = {
                "id": f"{meta['id']}-{player_id}",
                "del_player_id": row["slug"],
                "full_name": row["name"],
                "jersey_number": row["jersey"],
                "position": position,
                "handedness": item["shoots"],
                "stats": (
                    build_goalie_stats(row, goalies.get(row["slug"]))
                    if position == "G"
                    else build_skater_stats(row, shots.get(row["slug"], 0))
                ),
            }
            if item["weight"] is not None:
                player["weight_lbs"] = item["weight"]
            players.append(player)
            if item["fallback"]:
                unverified.append(
                    {
                        "team": meta["abbrev"],
                        "name": row["name"],
                        "jersey": row["jersey"],
                        "position": position,
                        "needs": "handedness",
                        "fallback": "L",
                    }
                )
            if item["ambiguous"] and not item.get("accepted"):
                unverified.append(
                    {
                        "team": meta["abbrev"],
                        "name": row["name"],
                        "jersey": row["jersey"],
                        "position": position,
                        "needs": "position",
                        "listed": item["ep_pos"],
                        "fallback": position,
                    }
                )
        players.sort(key=lambda player: (player["position"] != "G", player["jersey_number"], player["full_name"]))
        if not any(player["position"] == "G" for player in players):
            raise RuntimeError(f"{meta['abbrev']} has no goalie")
        if len(players) > 80:
            raise RuntimeError(f"{meta['abbrev']} roster exceeds 80")
        teams_out.append(
            {
                "id": meta["id"],
                "league_id": "del",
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
            "Official 2025-2026 PENNY DEL import. Club membership, jerseys, and "
            "regular-season stats come from the penny-del.org 2025-26 Hauptrunde "
            "pages. Complete official bios supply handedness and weight. Specific "
            "forward slots come from EliteProspects 2025-26 season rosters. A "
            "forward listed only as F or W stays on the roster and takes C when "
            "the official faceoff count is high, otherwise the forward slot the "
            "club needs most. Missing handedness uses Left (L) and is listed in "
            "docs/UNVERIFIED_PLAYERS.md. Full season rosters are kept here; the "
            "NHL '94 encoder selects a match-ready 26-man subset."
        ),
        "source": {
            "skater_stats": BASIS_URL,
            "shots": SHOTS_URL,
            "goalie_stats": GOALIE_URL,
            "bios": f"{SITE}/statistik/spielerdetails/hauptrunde-2526/<player>/details",
            "standings": f"{SITE}/statistik/saison-2025-26/hauptrunde/tabelle",
            "positions": "EliteProspects 2025-2026 DEL team rosters",
        },
        "leagues": [
            {
                "id": "del",
                "name": "PENNY DEL",
                "short_name": "DEL",
                "country": "Germany",
                "pyramid_id": "germany",
                "tier": 1,
                "promotes_to": "",
                "relegates_to": "del2",
                "rink_standard": "iihf",
                "rules": {
                    "notes": (
                        "2025-2026 PENNY DEL. Places 1-6 enter the playoffs and "
                        "places 7-10 enter the pre-playoffs. The bottom club "
                        "relegates to DEL2. Dresdner Eislöwen finished 14th and "
                        "were relegated."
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
    positions = [row for row in unverified if row["needs"] == "position"]
    print(f"handedness fallbacks: {len(hands)}", file=sys.stderr)
    for row in hands:
        print(
            f"  {row['team']} #{row['jersey']} {row['name']} {row['position']} fallback L",
            file=sys.stderr,
        )
    print(f"ambiguous positions: {len(positions)}", file=sys.stderr)
    for row in positions:
        print(
            f"  {row['team']} #{row['jersey']} {row['name']} listed {row['listed']} -> {row['position']}",
            file=sys.stderr,
        )
    report = Path(args.cache_dir) / "unverified_del.json"
    report.write_text(json.dumps(unverified, indent=2, ensure_ascii=False) + "\n", encoding="utf-8")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
