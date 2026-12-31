#!/usr/bin/env python3
"""Start Game path: SKA vs TOR with a 5-minute period reaches the pre-game screen.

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

# Verified on CRC32 9438F5DD.
PLAY_MODE = 0xD048
PERIOD = 0xD050
MENU_TEAM1 = 0xD04C
MENU_TEAM2 = 0xD04E
HOME_TEAM = 0xC330
AWAY_TEAM = 0xC332
VBLANK = 0xB03A
PREGAME_VBLANK = 0x00015D9A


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


def read_long(ram: bytes, addr: int) -> int:
    return (ram[addr] << 24) | (ram[addr + 1] << 16) | (ram[addr + 2] << 8) | ram[addr + 3]


def main() -> int:
    rom = os.environ.get("NHL94_ROM_PATH", "")
    if not rom or not Path(rom).is_file():
        return skip("NHL94_ROM_PATH is unset or missing")
    exe = find_exe()
    if exe is None:
        return skip("NHL94Recomp has not been built")

    with tempfile.TemporaryDirectory(prefix="nhl94-pregame-") as tmp:
        tmp_path = Path(tmp)
        shot = tmp_path / "pregame.png"
        ram_path = tmp_path / "pregame.ram"
        script = tmp_path / "pregame.input"
        script.write_text(
            "\n".join(
                [
                    "WAIT 500",
                    f"SCREENSHOT {shot}",
                    f"DUMP_RAM {ram_path}",
                    "EXIT",
                    "",
                ]
            ),
            encoding="utf-8",
        )
        env = os.environ.copy()
        if os.name != "nt":
            env.setdefault("SDL_VIDEODRIVER", "dummy")
            env.setdefault("SDL_AUDIODRIVER", "dummy")
            env.setdefault("SDL_RENDER_DRIVER", "software")
        cmd = [
            str(exe),
            str(rom),
            "--no-launcher",
            "--turbo",
            "--max-frames",
            "700",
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
            "--period-length",
            "5",
            "--quick-start",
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
        log_path = tmp_path / "pregame.log"
        log_path.write_text(proc.stdout, encoding="utf-8")
        if proc.returncode != 0:
            raise RuntimeError(f"runner exited {proc.returncode}\n{proc.stdout[-2000:]}")
        if "pre-game screen is ready" not in proc.stdout:
            raise RuntimeError(f"Start Game did not reach the pre-game screen\n{proc.stdout[-2000:]}")
        if not shot.is_file() or not ram_path.is_file():
            raise RuntimeError(f"pre-game capture missing\n{proc.stdout[-2000:]}")
        ram = ram_path.read_bytes()
        if len(ram) != 0x10000:
            raise RuntimeError(f"RAM dump is {len(ram)} bytes")
        play_mode = read_word(ram, PLAY_MODE)
        period = read_word(ram, PERIOD)
        team1 = read_word(ram, MENU_TEAM1)
        team2 = read_word(ram, MENU_TEAM2)
        home = read_word(ram, HOME_TEAM)
        away = read_word(ram, AWAY_TEAM)
        vblank = read_long(ram, VBLANK)
        print(
            f"pre-game: mode={play_mode} period={period} Team 1={team1} Team 2={team2} "
            f"home={home} away={away} vblank=${vblank:06X}"
        )
        if play_mode != 0:
            raise RuntimeError(f"Play Mode is {play_mode}, expected Exhibition/Regular Season 0")
        if period != 0:
            raise RuntimeError(f"period length word is {period}, expected 0 for 5 minutes")
        if team1 != 0 or home != 0:
            raise RuntimeError(f"home side is not slot 0: Team 1={team1} home={home}")
        if team2 != 1 or away != 1:
            raise RuntimeError(f"away side is not slot 1: Team 2={team2} away={away}")
        if vblank != PREGAME_VBLANK:
            raise RuntimeError(f"VBlank handler is ${vblank:06X}, expected the pre-game screen")
        artifact = os.environ.get("NHL94_PREGAME_SHOT", "")
        if artifact:
            Path(artifact).write_bytes(shot.read_bytes())
    return 0


if __name__ == "__main__":
    try:
        sys.exit(main())
    except Exception as exc:  # noqa: BLE001 - CTest wants a non-zero exit and the reason
        print(f"FAIL: {exc}", file=sys.stderr)
        sys.exit(1)
