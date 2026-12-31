#!/usr/bin/env python3
"""SKA vs TOR hides the 1994 center-ice logo and pre-game slot banners.

Skipped (exit 77) when NHL94_ROM_PATH is unset or the runner has not been built.
The ROM is never written.
"""

from __future__ import annotations

import hashlib
import os
import struct
import subprocess
import sys
import tempfile
import zlib
from pathlib import Path

SKIP = 77

# Verified on CRC32 9438F5DD. Banner tiles for slots 0 and 1, 44 tiles.
BANNER_TILE_BASE = 1255
# Slots 0 and 1, Anaheim and Boston, used by the injected classic-menus path.
ORIGINAL_BANNER_SHA1 = "59a76f815141c87dcbabc175e61101f4ec8ae071"
# --world-off keeps the stock Montreal and Los Angeles slots.
WORLD_OFF_BANNER_SHA1 = "9ca1898d05f2df90cc990f5f9667a3446b294605"
LOGO_TILE_END = 0xB020
BANNER_TILE_WORD = 0xB022
ICE_COLORS = {(146, 255, 255), (206, 255, 255)}
# Banner tile rectangles on the 256x224 pre-game capture, inside the metal frame.
BANNER_BOXES = ((24, 16, 112, 32), (144, 16, 232, 32))
BANNER_COLORS = {(0, 0, 0), (255, 255, 255)}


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


def runner_env() -> dict[str, str]:
    env = os.environ.copy()
    if os.name != "nt":
        env.setdefault("SDL_VIDEODRIVER", "dummy")
        env.setdefault("SDL_AUDIODRIVER", "dummy")
        env.setdefault("SDL_RENDER_DRIVER", "software")
    return env


def run_script(exe: Path, rom: Path, script: Path, extra: list[str], log_path: Path) -> str:
    cmd = [
        str(exe),
        str(rom),
        "--no-launcher",
        "--turbo",
        "--max-frames",
        "2400",
        "--input-script",
        str(script),
        *extra,
    ]
    proc = subprocess.run(
        cmd,
        cwd=str(exe.parent),
        env=runner_env(),
        stdout=subprocess.PIPE,
        stderr=subprocess.STDOUT,
        text=True,
        timeout=120,
        check=False,
    )
    log_path.write_text(proc.stdout, encoding="utf-8")
    if proc.returncode != 0:
        raise RuntimeError(f"runner exited {proc.returncode}\n{proc.stdout[-2000:]}")
    return proc.stdout


def logo_nonzero(vram: bytes, ram: bytes) -> int:
    end = read_word(ram, LOGO_TILE_END)
    if end < 24:
        raise RuntimeError(f"center-ice tile end is {end}")
    base = end - 24
    return sum(1 for byte in vram[base * 32 : end * 32] if byte)


def banner_sha1(vram: bytes) -> str:
    return hashlib.sha1(vram[BANNER_TILE_BASE * 32 : (BANNER_TILE_BASE + 44) * 32]).hexdigest()


def logo_sprite_nonzero(vram: bytes) -> int:
    # Pre-game slot logos use tiles 540-543 on CRC32 9438F5DD.
    return sum(1 for byte in vram[540 * 32 : 544 * 32] if byte)


def load_rgb(path: Path) -> tuple[int, int, bytes]:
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
    stride = width * 3
    pixels = bytearray(height * stride)
    prev = bytearray(stride)
    index = 0
    for y in range(height):
        filt = raw[index]
        index += 1
        row = bytearray(raw[index : index + stride])
        index += stride
        for x in range(stride):
            left = row[x - 3] if x >= 3 else 0
            up = prev[x]
            up_left = prev[x - 3] if x >= 3 else 0
            if filt == 1:
                row[x] = (row[x] + left) & 255
            elif filt == 2:
                row[x] = (row[x] + up) & 255
            elif filt == 3:
                row[x] = (row[x] + ((left + up) // 2)) & 255
            elif filt == 4:
                estimate = left + up - up_left
                pa, pb, pc = abs(estimate - left), abs(estimate - up), abs(estimate - up_left)
                nearest = left if pa <= pb and pa <= pc else (up if pb <= pc else up_left)
                row[x] = (row[x] + nearest) & 255
            elif filt != 0:
                raise RuntimeError(f"{path} uses PNG filter {filt}")
        pixels[y * stride : (y + 1) * stride] = row
        prev = row
    return width, height, bytes(pixels)


def pixel_at(pixels: bytes, width: int, x: int, y: int) -> tuple[int, int, int]:
    offset = (y * width + x) * 3
    return pixels[offset], pixels[offset + 1], pixels[offset + 2]


def check_banner_pixels(shot: Path) -> None:
    width, height, pixels = load_rgb(shot)
    if (width, height) != (256, 224):
        raise RuntimeError(f"pre-game screenshot is {(width, height)}, expected 256x224")
    for box in BANNER_BOXES:
        x0, y0, x1, y1 = box
        saw_black = False
        saw_white = False
        for y in range(y0, y1):
            for x in range(x0, x1):
                pixel = pixel_at(pixels, width, x, y)
                if pixel not in BANNER_COLORS:
                    raise RuntimeError(f"banner pixel {(x, y)} is {pixel}, expected black or white")
                if pixel == (0, 0, 0):
                    saw_black = True
                else:
                    saw_white = True
        if not saw_black or not saw_white:
            raise RuntimeError(f"banner {box} is missing black or white text")


def check_world_ice(shot: Path, vram: bytes, ram: bytes) -> None:
    blank = logo_nonzero(vram, ram)
    if blank != 0:
        raise RuntimeError(f"center-ice logo tiles still have {blank} non-zero bytes")
    width, height, pixels = load_rgb(shot)
    if (width, height) != (256, 224):
        raise RuntimeError(f"faceoff screenshot is {(width, height)}, expected 256x224")
    # Interior of the old logo, above the center red line and left of the dot.
    for y in range(152, 158):
        for x in range(108, 118):
            pixel = pixel_at(pixels, width, x, y)
            if pixel not in ICE_COLORS:
                raise RuntimeError(f"logo rectangle pixel {(x, y)} is {pixel}, not plain ice")
    reds = 0
    for y in range(159, 166):
        for x in range(100, 160):
            red, green, blue = pixel_at(pixels, width, x, y)
            if red > 150 and green < 100 and blue < 140:
                reds += 1
    if reds < 20:
        raise RuntimeError(f"center red line is missing ({reds} red pixels)")


def classic_boot_lines(pre_shot: Path, pre_vram: Path, pre_ram: Path, ice_shot: Path, ice_vram: Path, ice_ram: Path) -> list[str]:
    return [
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
        "PRESS C 6",
        "WAIT 80",
        "PRESS START 6",
        "WAIT 160",
        f"SCREENSHOT {pre_shot}",
        f"DUMP_VRAM {pre_vram}",
        f"DUMP_RAM {pre_ram}",
        "PRESS START 4",
        "WAIT 200",
        "PRESS C 8",
        "WAIT 40",
        f"SCREENSHOT {ice_shot}",
        f"DUMP_VRAM {ice_vram}",
        f"DUMP_RAM {ice_ram}",
        "EXIT",
        "",
    ]


def main() -> int:
    rom = os.environ.get("NHL94_ROM_PATH", "")
    if not rom or not Path(rom).is_file():
        return skip("NHL94_ROM_PATH is unset or missing")
    exe = find_exe()
    if exe is None:
        return skip("NHL94Recomp has not been built")

    with tempfile.TemporaryDirectory(prefix="nhl94-rink-art-") as tmp:
        tmp_path = Path(tmp)
        pre_shot = tmp_path / "pregame.png"
        pre_vram = tmp_path / "pregame.vram"
        pre_ram = tmp_path / "pregame.ram"
        ice_shot = tmp_path / "faceoff.png"
        ice_vram = tmp_path / "faceoff.vram"
        ice_ram = tmp_path / "faceoff.ram"
        script = tmp_path / "rink.input"
        script.write_text(
            "\n".join(
                [
                    "WAIT 420",
                    f"SCREENSHOT {pre_shot}",
                    f"DUMP_VRAM {pre_vram}",
                    f"DUMP_RAM {pre_ram}",
                    "PRESS START 4",
                    "WAIT 200",
                    "PRESS C 8",
                    "WAIT 40",
                    f"SCREENSHOT {ice_shot}",
                    f"DUMP_VRAM {ice_vram}",
                    f"DUMP_RAM {ice_ram}",
                    "EXIT",
                    "",
                ]
            ),
            encoding="utf-8",
        )
        log = run_script(
            exe,
            Path(rom),
            script,
            [
                "--quick-start",
                "--home-league",
                "khl",
                "--home",
                "SKA",
                "--away-league",
                "nhl",
                "--away",
                "TOR",
            ],
            tmp_path / "world.log",
        )
        if "pre-game screen is ready" not in log:
            raise RuntimeError(f"World Edition path did not reach the pre-game screen\n{log[-2000:]}")
        pre_ram_bytes = pre_ram.read_bytes()
        pre_vram_bytes = pre_vram.read_bytes()
        if read_word(pre_ram_bytes, BANNER_TILE_WORD) != BANNER_TILE_BASE:
            raise RuntimeError("pre-game banner tile base moved")
        if banner_sha1(pre_vram_bytes) == ORIGINAL_BANNER_SHA1:
            raise RuntimeError("pre-game banners still contain the 1994 slot city art")
        if logo_sprite_nonzero(pre_vram_bytes) != 0:
            raise RuntimeError("pre-game slot logo sprites are still drawn")
        check_banner_pixels(pre_shot)
        check_world_ice(ice_shot, ice_vram.read_bytes(), ice_ram.read_bytes())
        print("world edition: pre-game banners replaced and center ice is plain")

        for flag, label in (("--classic-menus", "classic-menus"), ("--world-off", "world-off")):
            c_pre_shot = tmp_path / f"{label}-pre.png"
            c_pre_vram = tmp_path / f"{label}-pre.vram"
            c_pre_ram = tmp_path / f"{label}-pre.ram"
            c_ice_shot = tmp_path / f"{label}-ice.png"
            c_ice_vram = tmp_path / f"{label}-ice.vram"
            c_ice_ram = tmp_path / f"{label}-ice.ram"
            c_script = tmp_path / f"{label}.input"
            c_script.write_text(
                "\n".join(classic_boot_lines(c_pre_shot, c_pre_vram, c_pre_ram, c_ice_shot, c_ice_vram, c_ice_ram)),
                encoding="utf-8",
            )
            extra = [flag]
            if flag == "--classic-menus":
                extra.extend(["--home-league", "khl", "--home", "SKA", "--away-league", "nhl", "--away", "TOR"])
            run_script(exe, Path(rom), c_script, extra, tmp_path / f"{label}.log")
            kept = logo_nonzero(c_ice_vram.read_bytes(), c_ice_ram.read_bytes())
            if kept < 100:
                raise RuntimeError(f"{label} cleared the original center-ice logo ({kept} bytes)")
            expected = WORLD_OFF_BANNER_SHA1 if flag == "--world-off" else ORIGINAL_BANNER_SHA1
            if banner_sha1(c_pre_vram.read_bytes()) != expected:
                raise RuntimeError(f"{label} changed the 1994 pre-game banner art")
            print(f"{label}: original slot art is unchanged")

        artifact_pre = os.environ.get("NHL94_PREGAME_ART_SHOT", "")
        artifact_ice = os.environ.get("NHL94_ICE_ART_SHOT", "")
        if artifact_pre:
            Path(artifact_pre).write_bytes(pre_shot.read_bytes())
        if artifact_ice:
            Path(artifact_ice).write_bytes(ice_shot.read_bytes())
    return 0


if __name__ == "__main__":
    try:
        sys.exit(main())
    except Exception as exc:  # noqa: BLE001 - CTest wants a non-zero exit and the reason
        print(f"FAIL: {exc}", file=sys.stderr)
        sys.exit(1)
