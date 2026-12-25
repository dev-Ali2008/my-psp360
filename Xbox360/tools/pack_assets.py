#!/usr/bin/env python3
"""Pack a PSP homebrew game directory into the unencrypted assets.bin container.

The container stores only numeric slot ids and raw file bytes. The frontend
(Xbox360/main.cpp, ExtractPackedGame) unpacks the slots into game:/ppsspp/data
and boots the first one directly. The EBOOT is patched with equal-length
neutral names for its external data files so the extracted tree stays neutral.
"""

import argparse
import os
import shutil
import struct
from pathlib import Path

SLOT_BOOT = 1
SLOT_SPRITES = 2
SLOT_SFX = 3
SLOT_MUSIC = 4
SLOT_SAVE = 5
SLOT_CONTROLS = 6

EBOOT_REPLACEMENTS = {
    b"assets_psp": b"data_files",
    b"nt_sprites.pak": b"spr_pack00.bin",
    b"nt_sfx.pak": b"sfx_00.bin",
    b"nt_music.pak": b"audio_00.bin",
    b"nt_psp.log": b"run_00.log",
}


def patched_eboot(path: Path) -> bytes:
    data = path.read_bytes()
    for old, new in EBOOT_REPLACEMENTS.items():
        if len(old) != len(new):
            raise ValueError(f"replacement length mismatch: {old!r} -> {new!r}")
        count = data.count(old)
        if count == 0:
            raise ValueError(f"{old.decode()} not found in {path}")
        data = data.replace(old, new)
        print(f"patched {old.decode()} -> {new.decode()} ({count}x)")
    return data


def entries(src: Path):
    yield SLOT_BOOT, src / "EBOOT.PBP", True
    yield SLOT_SPRITES, src / "assets_psp" / "nt_sprites.pak", False
    yield SLOT_SFX, src / "assets_psp" / "nt_sfx.pak", False
    yield SLOT_MUSIC, src / "assets_psp" / "nt_music.pak", False
    yield SLOT_SAVE, src / "save.dat", False
    yield SLOT_CONTROLS, src / "controls.cfg", False


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("src", type=Path, help="NT_PSP directory containing EBOOT.PBP")
    parser.add_argument("out", type=Path, help="output assets.bin")
    args = parser.parse_args()

    out_dir = args.out.parent
    out_dir.mkdir(parents=True, exist_ok=True)
    with args.out.open("wb") as out:
        out.write(b"PXDATA01")
        out.write(struct.pack(">I", len(list(entries(args.src)))))
        for slot, path, is_boot in entries(args.src):
            if not path.is_file():
                raise FileNotFoundError(path)
            if is_boot:
                data = patched_eboot(path)
                out.write(bytes([slot]) + struct.pack(">I", len(data)))
                out.write(data)
            else:
                size = os.path.getsize(path)
                out.write(bytes([slot]) + struct.pack(">I", size))
                with path.open("rb") as src:
                    shutil.copyfileobj(src, out, 1024 * 1024)
            print(f"slot {slot}: {path.name} ({os.path.getsize(path)} bytes)")

    print(f"wrote {args.out} ({args.out.stat().st_size} bytes)")


if __name__ == "__main__":
    main()
