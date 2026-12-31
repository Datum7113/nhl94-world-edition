#!/usr/bin/env python3
"""Boot the hooked NHL94Recomp runner and reject the checksum-fail red screen.

The frame-240 capture uses --classic-menus so the 1994 boot is visible.
The World Edition quick-start path hides that window until the pre-game screen.


Skipped (exit 77) when NHL94_ROM_PATH is unset or the runner has not been built.
The ROM is never written.
"""

from __future__ import annotations

import os
import struct
import subprocess
import sys
import tempfile
import zlib
from collections import Counter
from pathlib import Path

SKIP = 77
RED_FAIL_HASH = "0xEDC11D7398881325"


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


def png_pixels(path: Path) -> tuple[int, int, Counter]:
    data = path.read_bytes()
    if data[:8] != b"\x89PNG\r\n\x1a\n":
        raise RuntimeError(f"{path} is not a PNG")
    pos = 8
    width = height = 0
    color = 0
    idat = b""
    while pos < len(data):
        size = int.from_bytes(data[pos : pos + 4], "big")
        kind = data[pos + 4 : pos + 8]
        chunk = data[pos + 8 : pos + 8 + size]
        pos += 12 + size
        if kind == b"IHDR":
            width, height = struct.unpack(">II", chunk[:8])
            color = chunk[9]
        elif kind == b"IDAT":
            idat += chunk
        elif kind == b"IEND":
            break
    if color != 2:
        raise RuntimeError(f"{path} is not an RGB PNG")
    raw = zlib.decompress(idat)
    bpp = 3
    stride = width * bpp
    index = 0
    prev = bytearray(stride)
    counts: Counter = Counter()

    def paeth(a: int, b: int, c: int) -> int:
        p = a + b - c
        pa, pb, pc = abs(p - a), abs(p - b), abs(p - c)
        if pa <= pb and pa <= pc:
            return a
        if pb <= pc:
            return b
        return c

    for _ in range(height):
        filt = raw[index]
        index += 1
        row = bytearray(raw[index : index + stride])
        index += stride
        for x in range(stride):
            left = row[x - bpp] if x >= bpp else 0
            up = prev[x]
            up_left = prev[x - bpp] if x >= bpp else 0
            if filt == 1:
                row[x] = (row[x] + left) & 255
            elif filt == 2:
                row[x] = (row[x] + up) & 255
            elif filt == 3:
                row[x] = (row[x] + ((left + up) // 2)) & 255
            elif filt == 4:
                row[x] = (row[x] + paeth(left, up, up_left)) & 255
        prev = row
        for x in range(width):
            counts[tuple(row[x * 3 : x * 3 + 3])] += 1
    return width, height, counts


def assert_not_red(path: Path, log: str, label: str) -> None:
    if RED_FAIL_HASH.lower() in log.lower():
        raise RuntimeError(f"{label}: framebuffer hash is the solid-red checksum failure")
    width, height, counts = png_pixels(path)
    pixels = width * height
    red = sum(n for (r, g, b), n in counts.items() if r >= 200 and g < 40 and b < 40)
    if len(counts) < 2 or red / pixels > 0.90:
        top = counts.most_common(3)
        raise RuntimeError(f"{label}: screen looks like the solid-red failure state: {top}")
    print(f"{label}: {width}x{height} unique={len(counts)} red_frac={red / pixels:.3f}")


def run_boot(exe: Path, rom: Path, extra: list[str], shot: Path, log_path: Path) -> str:
    script = shot.with_suffix(".input")
    script.write_text(f"WAIT 240\nSCREENSHOT {shot}\nEXIT\n", encoding="utf-8")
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
        "300",
        "--hash-frames",
        "60",
        "--input-script",
        str(script),
        *extra,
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
    if not shot.is_file():
        raise RuntimeError(f"runner did not write {shot}\n{proc.stdout[-2000:]}")
    return proc.stdout


def main() -> int:
    rom = os.environ.get("NHL94_ROM_PATH", "")
    if not rom or not Path(rom).is_file():
        return skip("NHL94_ROM_PATH is unset or missing")
    exe = find_exe()
    if exe is None:
        return skip("NHL94Recomp has not been built")

    with tempfile.TemporaryDirectory(prefix="nhl94-boot-") as tmp:
        tmp_path = Path(tmp)
        injected_shot = tmp_path / "injected240.png"
        injected_log = run_boot(
            exe,
            Path(rom),
            [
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
            ],
            injected_shot,
            tmp_path / "injected.log",
        )
        if "injected into slots" not in injected_log:
            raise RuntimeError("injected boot did not report a successful injection")
        assert_not_red(injected_shot, injected_log, "injected")

        off_shot = tmp_path / "world_off240.png"
        off_log = run_boot(
            exe,
            Path(rom),
            ["--world-off"],
            off_shot,
            tmp_path / "world_off.log",
        )
        if "booting the unmodified cartridge image" not in off_log:
            raise RuntimeError("--world-off did not skip injection")
        if "injected into slots" in off_log:
            raise RuntimeError("--world-off still injected a match")
        assert_not_red(off_shot, off_log, "world-off")
    return 0


if __name__ == "__main__":
    try:
        sys.exit(main())
    except Exception as exc:  # noqa: BLE001 - CTest wants a non-zero exit and the reason
        print(f"FAIL: {exc}", file=sys.stderr)
        sys.exit(1)
