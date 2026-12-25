#!/usr/bin/env python3
"""Pack assets/ui_images into the opaque unencrypted assets/ui.bin archive."""

import argparse
import struct
from pathlib import Path

FILES = [
    (1, "bg.png"),
    (2, "buttons.svg"),
    (3, "drop_shadow.png"),
    (4, "icon.png"),
    (5, "icon_gold.png"),
    (6, "images.svg"),
    (7, "psp_display.png"),
    (8, "retroachievements_logo.png"),
    (9, "stick.png"),
    (10, "stick_line.png"),
    (11, "xmb_icon.png"),
]


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("src", type=Path, help="assets directory containing ui_images")
    parser.add_argument("out", type=Path, help="output ui.bin")
    args = parser.parse_args()

    ui_dir = args.src / "ui_images"
    args.out.parent.mkdir(parents=True, exist_ok=True)
    with args.out.open("wb") as out:
        out.write(b"PXUI0001")
        out.write(struct.pack(">I", len(FILES)))
        for slot, name in FILES:
            data = (ui_dir / name).read_bytes()
            out.write(bytes([slot]))
            out.write(struct.pack(">I", len(data)))
            out.write(data)
            print(f"slot {slot}: {name} ({len(data)} bytes)")

    print(f"wrote {args.out} ({args.out.stat().st_size} bytes)")


if __name__ == "__main__":
    main()
