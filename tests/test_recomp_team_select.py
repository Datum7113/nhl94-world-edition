#!/usr/bin/env python3
"""Reach NHL '94 team select and check the injected clubs are preselected.

Skipped (exit 77) when NHL94_ROM_PATH is unset or the runner has not been built.
The ROM is never written.
"""

from __future__ import annotations

import os
import subprocess
import sys
import tempfile
from pathlib import Path

SKIP = 77

# Verified on CRC32 9438F5DD. Team 1 is home, Team 2 is the visitor.
MENU_TEAM1 = 0xD04C
MENU_TEAM2 = 0xD04E
HOME_TEAM = 0xC330
AWAY_TEAM = 0xC332


def skip(message: str) -> int:
    print(f"SKIP: {message}")
    return SKIP


def find_exe() -> Path | None:
    env = os.environ.get("NHL94_RECOMP_EXE", "")
    candidates = []
    if env:
        candidates.append(Path(env))
    root = Path(__file__).resolve().parents[1]
    candidates.extend(
        [
            root / "build-recomp" / "nhl94recomp-build" / "NHL94Recomp",
            root / "build-recomp" / "nhl94recomp-build" / "Release" / "NHL94Recomp.exe",
            root / "build" / "nhl94recomp-build" / "NHL94Recomp",
            root / "build" / "nhl94recomp-build" / "Release" / "NHL94Recomp.exe",
        ]
    )
    for path in candidates:
        if path.is_file():
            return path
    return None


def read_word(ram: bytes, addr: int) -> int:
    return (ram[addr] << 8) | ram[addr + 1]


def run_script(exe: Path, rom: Path, script: Path, log_path: Path) -> str:
    env = os.environ.copy()
    if os.name != "nt":
        env.setdefault("SDL_VIDEODRIVER", "dummy")
        env.setdefault("SDL_AUDIODRIVER", "dummy")
        env.setdefault("SDL_RENDER_DRIVER", "software")
    cmd = [
        str(exe),
        str(rom),
        "--no-launcher",
        "--max-frames",
        "1600",
        "--input-script",
        str(script),
        "--home-league",
        "khl",
        "--home",
        "SKA",
        "--away-league",
        "nhl",
        "--away",
        "TOR",
        "--rating-mode",
        "world",
        "--classic-menus",
    ]
    proc = subprocess.run(
        cmd,
        cwd=str(exe.parent),
        env=env,
        stdout=subprocess.PIPE,
        stderr=subprocess.STDOUT,
        text=True,
        timeout=90,
        check=False,
    )
    log_path.write_text(proc.stdout, encoding="utf-8")
    if proc.returncode != 0:
        raise RuntimeError(f"runner exited {proc.returncode}\n{proc.stdout[-2000:]}")
    return proc.stdout


def main() -> int:
    rom = os.environ.get("NHL94_ROM_PATH", "")
    if not rom or not Path(rom).is_file():
        return skip("NHL94_ROM_PATH is unset or missing")
    exe = find_exe()
    if exe is None:
        return skip("NHL94Recomp has not been built")

    with tempfile.TemporaryDirectory(prefix="nhl94-team-select-") as tmp:
        tmp_path = Path(tmp)
        shot = tmp_path / "team_select.png"
        ram_path = tmp_path / "team_select.ram"
        scroll_shot = tmp_path / "team_select_scrolled.png"
        scroll_ram = tmp_path / "team_select_scrolled.ram"
        script = tmp_path / "team_select.input"
        script.write_text(
            "\n".join(
                [
                    "WAIT 500",
                    "PRESS START 6",
                    "WAIT 80",
                    "PRESS START 6",
                    "WAIT 80",
                    "PRESS C 6",
                    "WAIT 80",
                    "PRESS START 6",
                    "WAIT 90",
                    f"SCREENSHOT {shot}",
                    f"DUMP_RAM {ram_path}",
                    # Leave the preselected rows, then scroll both sides across
                    # the injected slots and the original 1994 clubs.
                    "PRESS DOWN 4",
                    "WAIT 8",
                    "PRESS DOWN 4",
                    "WAIT 8",
                    "PRESS LEFT 4",
                    "WAIT 8",
                    "PRESS LEFT 4",
                    "WAIT 8",
                    "PRESS DOWN 4",
                    "WAIT 8",
                    "PRESS RIGHT 4",
                    "WAIT 8",
                    "PRESS RIGHT 4",
                    "WAIT 8",
                    "PRESS RIGHT 4",
                    "WAIT 20",
                    f"SCREENSHOT {scroll_shot}",
                    f"DUMP_RAM {scroll_ram}",
                    "EXIT",
                    "",
                ]
            ),
            encoding="utf-8",
        )
        log = run_script(exe, Path(rom), script, tmp_path / "team_select.log")
        if "injected into slots" not in log:
            raise RuntimeError("team-select boot did not report a successful injection")
        if "pick the replaced slots" in log:
            raise RuntimeError("startup hint still asks for the Anaheim and Boston slots")
        if not shot.is_file() or not ram_path.is_file():
            raise RuntimeError(f"team-select capture missing\n{log[-2000:]}")
        ram = ram_path.read_bytes()
        if len(ram) != 0x10000:
            raise RuntimeError(f"RAM dump is {len(ram)} bytes")
        team1 = read_word(ram, MENU_TEAM1)
        team2 = read_word(ram, MENU_TEAM2)
        home = read_word(ram, HOME_TEAM)
        away = read_word(ram, AWAY_TEAM)
        print(f"team select: Team 1={team1} Team 2={team2} home={home} away={away}")
        if team1 != 0 or home != 0:
            raise RuntimeError(f"home side is not the injected slot 0: Team 1={team1} home={home}")
        if team2 != 1 or away != 1:
            raise RuntimeError(f"away side is not the injected slot 1: Team 2={team2} away={away}")
        if not scroll_ram.is_file():
            raise RuntimeError("scrolling the team screen did not finish")
        scrolled = scroll_ram.read_bytes()
        scrolled_home = read_word(scrolled, MENU_TEAM1)
        scrolled_away = read_word(scrolled, MENU_TEAM2)
        print(f"after scroll: Team 1={scrolled_home} Team 2={scrolled_away}")
        if scrolled_home == team1 and scrolled_away == team2:
            raise RuntimeError("team-select scroll did not change either side")
        if not (0 <= scrolled_home < 28 and 0 <= scrolled_away < 28):
            raise RuntimeError("scrolled team index left the 28-slot range")
        if not scroll_shot.is_file() or scroll_shot.stat().st_size < 100:
            raise RuntimeError("scrolled team screen did not produce a screenshot")
    return 0


if __name__ == "__main__":
    try:
        sys.exit(main())
    except Exception as exc:  # noqa: BLE001 - CTest wants a non-zero exit and the reason
        print(f"FAIL: {exc}", file=sys.stderr)
        sys.exit(1)
