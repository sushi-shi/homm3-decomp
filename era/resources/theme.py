"""Read the launcher's static interface images from its packaged ASAR."""
import json
from pathlib import Path
import struct
import sys


# Paths are fixed here so an archive can never select files on the host.
IMAGES = {
    "era-background": ("bg/era_bg", 1320, 990),
    "era-emblem": ("game_logo/logo_era", 256, 256),
    "era-title": ("game_logo/logo_text_era", 93, 33),
    "era-tab": ("game_icon/icon_era", 36, 36),
    "vanilla-background": ("bg/complete_bg", 1320, 990),
    "vanilla-emblem": ("game_logo/logo_sod", 171, 200),
    "vanilla-tab": ("game_icon/icon_sod", 31, 36),
    "settings": ("settings", 16, 16),
    "icon_mm": ("icon_mm", 24, 24),
    "icon_tools": ("icon_tools", 30, 24),
    "icon_community": ("icon_community", 24, 24),
    "icon_creators": ("icon_creators", 19, 24),
    "icon_mod_browser": ("icon_mod_browser", 24, 24),
    "mm_texture": ("mm_texture", 255, 256),
}


def extract(archive, target):
    total = archive.stat().st_size
    with archive.open("rb") as stream:
        # Electron ASAR has a UInt32 pickle, then a JSON string pickle.
        size, header, inner, length = struct.unpack("<4I", stream.read(16))
        start = 8 + header
        if not (size == 4 and inner + 4 == header and length <= inner - 4
                and inner - 4 - length <= 3 and start <= min(total, 4 << 20)):
            raise ValueError("Malformed launcher archive index")
        index = json.loads(stream.read(length))
        target.mkdir(parents=True, exist_ok=True)

        def member(source, limit):
            entry = index
            for name in source.split("/"):
                entry = entry["files"][name]
            pos, count = start + int(entry["offset"]), entry["size"]
            if not (start <= pos and 24 <= count <= limit and pos + count <= total):
                raise ValueError(f"{source} is outside the launcher archive")
            stream.seek(pos)
            return stream.read(count)

        for font in ["NotoSans-Regular.ttf", "NotoSans-ExtraBold.ttf"]:
            data = member("public/styles/fonts/" + font, 1 << 20)
            if data[:4] != b"\x00\x01\x00\x00":
                raise ValueError(f"Unexpected font for {font}")
            (target / font).write_bytes(data)

        for label, (source, width, height) in IMAGES.items():
            png = member("public/assets/images/" + source + ".png", 12 << 20)
            if (png[:8] != b"\x89PNG\r\n\x1a\n" or png[12:16] != b"IHDR"
                    or struct.unpack(">II", png[16:24]) != (width, height)):
                raise ValueError(f"Unexpected image for {label}")
            (target / (label + ".png")).write_bytes(png)


if __name__ == "__main__":
    extract(Path(sys.argv[1]), Path(sys.argv[2]))
