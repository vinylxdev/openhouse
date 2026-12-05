# Fusion Pixel UI subsets

OpenHouse draws all its UI text in four subsets of the 12 px monospaced [Fusion Pixel Font 2026.11.10](https://github.com/TakWolf/fusion-pixel-font/releases/tag/2026.11.10): Simplified Chinese, Japanese and Korean, each with its upstream regional glyphs, and Latin for every other language (with Latin-1, Latin Extended-A and Cyrillic for device names). Each has ASCII, the English source text and the language picker names; the picker shows each name in its own subset. System fonts can supply additional characters in device names and user input.

The same labels rendered with ImGui and FreeType on Ubuntu at 100% UI scale, enlarged 2× for comparison.

![Simplified Chinese and Japanese labels using system Noto CJK and Fusion Pixel](preview.png)

The TTFs are checked in so ordinary builds work offline. After updating the catalogs, regenerate them from the upstream `fusion-pixel-font-12px-monospaced-ttf-v2026.11.10.zip` with Python and fonttools (generated with 4.69.1).

```sh
python3 scripts/subset-ui-fonts.py /path/to/fusion-pixel-font-12px-monospaced-ttf-v2026.11.10.zip
```

CI runs `scripts/check-ui-fonts.py`, which fails when a translation uses a character its subset doesn't have. Fusion Pixel doesn't have every character (`‹` for one), so if regenerating doesn't fix it, use another character in the translation.

The subsets are renamed OpenHouse UI Pixel. The upstream OFL 1.1 license and component notices ship in [licenses](licenses/).
