#!/usr/bin/env python3
"""Regenerate the bundled Fusion Pixel UI fonts from the upstream 12px monospaced TTF zip."""
import argparse
import hashlib
import re
from pathlib import Path
from zipfile import ZipFile

from fontTools import subset
from fontTools.ttLib import TTFont

ROOT = Path(__file__).resolve().parents[1]
LOCALES = ROOT / "resources/locales"
OUT = ROOT / "third_party/fusion-pixel"
RELEASE = "2026.11.10"
SHA256 = "2d13900c20b57a01c00eea13b1f050a96a3392d1db7fbf2b1b6b8aee59ca7859"


# Every UI face is Fusion Pixel: ASCII (with the printf format characters) and the English source text's characters
# in all of them; the Latin one also takes the blocks device names commonly use in Latin and Cyrillic scripts.
ASCII = set(range(0x20, 0x7F))
LATIN_EXTRA = set(range(0xA0, 0x180)) | set(range(0x400, 0x500)) | set(range(0x2010, 0x2028)) | {0x2030, 0x2039, 0x203A}


def write_subset(archive, name, upstream, languages, picker, extra=()):
    # Catalogs use literal UTF-8.
    chars = set(picker)
    for pot in LOCALES.glob("*.pot"):
        chars.update(pot.read_text(encoding="utf-8"))
    for language in languages:
        for po in (LOCALES / language).glob("*.po"):
            chars.update(po.read_text(encoding="utf-8"))
    points = {ord(c) for c in chars if ord(c) > 127 and c.isprintable()} | ASCII | set(extra)
    language = name

    with archive.open(f"fusion-pixel-12px-monospaced-{upstream}.ttf") as src:
        font = TTFont(src, recalcTimestamp=False)
        options = subset.Options()
        options.name_IDs = ["*"]  # Keep the original copyright and license metadata.
        options.name_languages = ["*"]
        cutter = subset.Subsetter(options=options)
        cutter.populate(unicodes=points)
        cutter.subset(font)
        family = f"OpenHouse UI Pixel {language}"
        postscript = f"OpenHousePixel-{language}"
        names = {1: family, 3: f"{postscript};{RELEASE}", 4: family, 6: postscript,
                 10: f"OpenHouse UI subset of Fusion Pixel Font {RELEASE} ({upstream})."}
        for record in font["name"].names:
            if record.nameID in names:
                record.string = names[record.nameID].encode(record.getEncoding())
        font.save(OUT / f"{postscript}.ttf")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("archive", type=Path)
    args = parser.parse_args()
    if hashlib.sha256(args.archive.read_bytes()).hexdigest() != SHA256:
        parser.error(f"expected the Fusion Pixel {RELEASE} 12px monospaced TTF release archive")
    picker = set()
    for po in LOCALES.glob("*/*.po"):
        for name in re.findall(r'X-Language-Name: ([^\\"]+)', po.read_text(encoding="utf-8")):
            picker.update(name)
    OUT.mkdir(parents=True, exist_ok=True)
    with ZipFile(args.archive) as archive:
        cjk = {"zh-Hans": "zh_hans", "ja": "ja", "ko": "ko"}
        for lang, upstream in cjk.items():
            write_subset(archive, lang, upstream, [lang], picker)
        others = [d.name for d in LOCALES.iterdir() if d.is_dir() and d.name not in cjk]
        write_subset(archive, "latin", "latin", others, picker, LATIN_EXTRA)
        for name in archive.namelist():
            if name == "OFL.txt" or name.startswith("LICENSES/") and name.endswith(".txt"):
                dest = OUT / "licenses" / name.removeprefix("LICENSES/")
                dest.parent.mkdir(parents=True, exist_ok=True)
                notice = re.sub(rb"[ \t]+(?=\r?$)", b"", archive.read(name), flags=re.MULTILINE)
                dest.write_bytes(notice)


if __name__ == "__main__":
    main()
