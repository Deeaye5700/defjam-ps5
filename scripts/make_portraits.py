#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""The stock fighters' pictures for the Towers page, read from YOUR OWN game files.

Taken from sweeax-exe's scripts/online-art.py (FFNY Online, github.com/sweeax-exe/ffny-online, GPL-3.0-or-later):
the same lookup of the choose-character portraits, kept to those and written where the PS5 port reads them.
Nothing is downloaded and no game bytes are in the repository: the pictures are made on your PC.

    python3 scripts/make_portraits.py <screens.viv> [<out folder>] [--all]

--all also takes the pictures of custom fighters (ids 128 and up): run it on the screens.viv your content packs were
composed into (the mod manager's content-files/screens/screens.viv) to get each custom fighter's own picture.

<screens.viv> is the game's screens/screens.viv (from your extracted copy of the disc). The pictures go to
ps5/assets/mods/portraits/<id>.png (id: the Battle-mode ID, 0..127); a picture that is already there is kept.
Needs Pillow (the HD texture tools already use it). Run it from ~/defjam-ps5, then package the game again.
"""
import re
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import hd_assets  # noqa: E402


def trim_padding(image, threshold=3.0):
    from PIL import ImageChops, ImageStat
    w, h = image.size
    rgb = image.convert("RGB")

    def column(x):
        return rgb.crop((x, 0, x + 1, h))

    def row(y):
        return rgb.crop((0, y, w, y + 1))

    right = w
    while right > w // 2 and sum(ImageStat.Stat(ImageChops.difference(column(right - 1), column(right - 2))).mean) < threshold:
        right -= 1
    bottom = h
    while bottom > h // 2 and sum(ImageStat.Stat(ImageChops.difference(row(bottom - 1), row(bottom - 2))).mean) < threshold:
        bottom -= 1
    return image.crop((0, 0, right, bottom))


def images(entry_blob):
    out = {}
    inner = dict(hd_assets.archive_entries(hd_assets.unpack_refpack(entry_blob)))
    for name, data in inner.items():
        if name.lower().endswith(".xsh"):
            for record, image in hd_assets.shpx_images(data):
                if image is not None:
                    out[record["name"].strip()] = image
    return out


def main():
    if len(sys.argv) < 2 or sys.argv[1] in ("-h", "--help"):
        print(__doc__)
        return 2
    args = [a for a in sys.argv[1:] if a != "--all"]
    every = "--all" in sys.argv[1:]
    src = Path(args[0])
    out = Path(args[1]) if len(args) > 1 else Path("ps5/assets/mods/portraits")
    if not src.is_file():
        print("No such file: %s" % src)
        return 1
    out.mkdir(parents=True, exist_ok=True)
    entries = dict(hd_assets.archive_entries(src.read_bytes()))
    wrote = kept = failed = 0
    for name, blob in entries.items():
        m = re.fullmatch(r"screens/portrait/p_CT/p_CT_(\d+)\.big", name)
        if not m:
            continue
        fid = int(m.group(1)) - 1            # p_CT_<n> is Battle-mode ID n-1
        if fid < 0 or (fid > 127 and not every):
            continue
        target = out / ("%d.png" % fid)
        if target.exists():
            kept += 1
            continue
        try:
            imgs = images(blob)
            if not imgs:
                failed += 1
                continue
            trim_padding(next(iter(imgs.values()))).save(target)
            wrote += 1
        except Exception as e:                 # one bad entry must not stop the rest
            print("fighter %d: %s" % (fid, e))
            failed += 1
    print("%d pictures written, %d already there, %d not readable -> %s" % (wrote, kept, failed, out))
    return 0 if wrote or kept else 1


if __name__ == "__main__":
    sys.exit(main())
