#!/usr/bin/env python3
"""Headless real-ROM checks for the original-game crash and flow fixes.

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
PREGAME_VBLANK = 0x00015D9A
VBLANK = 0xB03A
HOME_PTR = 0xC6EC
PENALTY_LIST = 0xC768
CLOCK = 0xC2EA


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


def run(exe: Path, rom: Path, script: Path, extra: list[str], log_path: Path) -> str:
    env = os.environ.copy()
    if os.name != "nt":
        env.setdefault("SDL_VIDEODRIVER", "dummy")
        env.setdefault("SDL_AUDIODRIVER", "dummy")
        env.setdefault("SDL_RENDER_DRIVER", "software")
    cmd = [str(exe), str(rom), "--no-launcher", "--turbo", "--max-frames", "4000", *extra,
           "--input-script", str(script)]
    proc = subprocess.run(cmd, cwd=str(exe.parent), env=env, stdout=subprocess.PIPE,
                          stderr=subprocess.STDOUT, timeout=120)
    log = proc.stdout.decode("utf-8", "replace")
    log_path.write_text(log, encoding="utf-8")
    if proc.returncode != 0:
        raise RuntimeError(f"runner exited {proc.returncode}\n{log[-2000:]}")
    return log


def main() -> int:
    rom = os.environ.get("NHL94_ROM_PATH", "")
    if not rom or not Path(rom).is_file():
        return skip("NHL94_ROM_PATH is unset or missing")
    exe = find_exe()
    if exe is None:
        return skip("NHL94Recomp has not been built")

    with tempfile.TemporaryDirectory(prefix="nhl94-bugfix-") as tmp:
        tmp_path = Path(tmp)

        # Injected SKA roster, stats, and a player card. A crash exits non-zero.
        ram_path = tmp_path / "roster.ram"
        script = tmp_path / "roster.input"
        script.write_text(
            "\n".join(
                [
                    "WAIT 420",
                    "PRESS DOWN 4",
                    "WAIT 8",
                    "PRESS DOWN 4",
                    "WAIT 8",
                    "PRESS DOWN 4",
                    "WAIT 8",
                    "PRESS C 6",
                    "WAIT 30",
                    "PRESS RIGHT 6",
                    "WAIT 20",
                    f"DUMP_RAM {ram_path}",
                    "EXIT",
                    "",
                ]
            ),
            encoding="utf-8",
        )
        log = run(
            exe,
            Path(rom),
            script,
            ["--quick-start", "--home-league", "khl", "--home", "SKA",
             "--away-league", "nhl", "--away", "TOR"],
            tmp_path / "roster.log",
        )
        if "injected into slots" not in log:
            raise RuntimeError("roster check did not inject the selected clubs")
        ram = ram_path.read_bytes()
        if read_long(ram, VBLANK) != PREGAME_VBLANK:
            raise RuntimeError("roster check left the pre-game screen")
        if read_long(ram, HOME_PTR) < 0x100000:
            raise RuntimeError("home roster pointer is not the 26-man expansion block")

        # Player card and user-record name entry for the injected home club.
        card_ram = tmp_path / "card.ram"
        card = tmp_path / "card.input"
        card.write_text(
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
                    "WAIT 200",
                    "PRESS C 6",
                    "WAIT 20",
                    "PRESS C 6",
                    "WAIT 20",
                    "PRESS DOWN 4",
                    "WAIT 6",
                    "PRESS DOWN 4",
                    "WAIT 6",
                    "PRESS DOWN 4",
                    "WAIT 6",
                    "PRESS DOWN 4",
                    "WAIT 6",
                    "PRESS DOWN 4",
                    "WAIT 6",
                    "PRESS DOWN 4",
                    "WAIT 6",
                    "PRESS DOWN 4",
                    "WAIT 6",
                    "PRESS START 6",
                    "WAIT 40",
                    f"DUMP_RAM {card_ram}",
                    "EXIT",
                    "",
                ]
            ),
            encoding="utf-8",
        )
        run(
            exe,
            Path(rom),
            card,
            ["--classic-menus", "--user-records", "on", "--home-league", "khl", "--home", "SKA",
             "--away-league", "nhl", "--away", "TOR"],
            tmp_path / "card.log",
        )
        if not card_ram.is_file() or card_ram.stat().st_size != 0x10000:
            raise RuntimeError("player-card and user-record check did not dump RAM")

        # Three simultaneous penalties and three simultaneous box exits.
        # Queue player bytes are on-ice object indexes. Types must be even.
        pen_ram = tmp_path / "penalty.ram"
        pen = tmp_path / "penalty.input"
        pen.write_text(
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
                    "PRESS START 6",
                    "WAIT 80",
                    "PRESS START 6",
                    "WAIT 80",
                    "PRESS START 6",
                    "WAIT 200",
                    "PRESS C 8",
                    "WAIT 80",
                    "WRITE_RAM8 FFB12D 10",
                    "WRITE_RAM8 FFB1AD 10",
                    "WRITE_RAM8 FFB22D 10",
                    "WRITE_RAM8 FFC300 02",
                    "WRITE_RAM8 FFC2EA 05",
                    "WRITE_RAM16 FFC3A4 1201",
                    "WRITE_RAM16 FFC3A6 1602",
                    "WRITE_RAM16 FFC3A8 1803",
                    "WRITE_RAM16 FFC3AA 0000",
                    "WAIT 1400",
                    "WRITE_RAM16 FFC738 0001",
                    "WRITE_RAM16 FFC740 0001",
                    "WRITE_RAM16 FFC754 0001",
                    "WAIT 250",
                    f"DUMP_RAM {pen_ram}",
                    "EXIT",
                    "",
                ]
            ),
            encoding="utf-8",
        )
        run(exe, Path(rom), pen, ["--world-off", "--penalties", "on"], tmp_path / "penalty.log")
        ram = pen_ram.read_bytes()
        if ram[PENALTY_LIST] != 0xFF:
            raise RuntimeError(
                f"penalty list did not clear after three exits: {ram[PENALTY_LIST:PENALTY_LIST+4].hex()}"
            )
        if ram[CLOCK] != 0:
            raise RuntimeError(f"clock stayed stopped after the penalty exits: {ram[CLOCK]:#x}")
        print("bugfix checks: roster, player card, user records, three penalties")
    return 0


if __name__ == "__main__":
    try:
        sys.exit(main())
    except Exception as exc:  # noqa: BLE001 - CTest wants a non-zero exit and the reason
        print(f"FAIL: {exc}", file=sys.stderr)
        sys.exit(1)
