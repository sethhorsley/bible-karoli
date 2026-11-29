# Bible KJV

Flipper Zero app for reading and saving King James Version passages offline.

This is a KJV edition of [Bible BSB](https://github.com/dpshde/bible-bsb) by [dpshde](https://github.com/dpshde) (Dylan Shade). The app code stays under the original MIT license.

[![Support on Ko-fi](https://ko-fi.com/img/githubbutton_sm.svg)](https://ko-fi.com/dpshade)

- `bible_kjv/` is the C app that ships. Build it with ufbt from that directory. The app id is `bible_kjv`.
- `src/` is the Rust prototype. Build it with `cargo build --release`. `scripts/validate.sh` checks that build. The package name is still `kindled_spark`. It reads KJV chapter JSON and shares `v=KJV` links.
- `garmin/` is still the upstream Berean Standard Bible watch app. It was not converted.

## Screens

The screenshots show the reader layout. `reader.png` was captured on the upstream app, so that frame still shows the previous wording of John 3.

<p align="center">
  <img src="screenshots/books.png" width="384" alt="KJV book list">
  <img src="screenshots/chapters.png" width="384" alt="KJV John chapters">
</p>
<p align="center">
  <img src="screenshots/verses.png" width="384" alt="KJV John 3 verse select">
  <img src="screenshots/reader.png" width="384" alt="KJV John 3 reader">
</p>

## Features

- **Offline KJV reading** — Browse all 66 books by chapter and verse range. The chapter text is bundled with the app.
- **Passage / verse-range support** — Read a full chapter or select a start/end verse range.
- **Save to collection** — Save passages on the SD card.
- **Share via NFC** — Generate a `route.bible` URL and write it to a Flipper `.nfc` file for easy NFC tag sharing.
- **Paginated reader** — Word-wrapped text with Up/Down line scrolling and Left/Right page navigation.

## Text

The bundled pack is the public-domain King James Version (1769), built by `scripts/fetch_kjv.py` from [aruljohn/Bible-kjv](https://github.com/aruljohn/Bible-kjv) at commit `a9aa4e55afbb3e095f57e4b14cd1f22c5ee8d7c9`. That repository's MIT license covers its JSON layout. The verse text is public domain. The script keeps the verses and writes `bible_kjv/assets/kjv.pack`.

- 66 books, 1,189 chapters, 31,102 verses. Verse numbers follow this source and the common printed KJV. Psalm superscriptions are not numbered, so Psalm 51:1 is "Have mercy upon me...". Verses many modern translations omit are present, including Matthew 17:21, Acts 8:37, and 1 John 5:7. 3 John has 14 verses. Psalm 119 has 176.
- Chapter summaries and psalm superscriptions are not in the source, so the pack has no section headings.
- Translator-supplied italics are not marked in the source. Those words are included as ordinary text. The Flipper font is plain ASCII, so curly apostrophes are folded to `'`.
- The largest chapter JSON is Psalms 119 at about 16KB, under the 20KB loader cap. The longest verse is Esther 8:9 (528 characters). Psalm 119 wraps to 801 lines, under the 832-line cap.

## Installation

From `bible_kjv/`, build with [ufbt](https://github.com/flipperdevices/flipperzero-ufbt) and install `dist/bible_kjv.fap`. The chapter text is bundled via `fap_file_assets` and is installed to `/ext/apps_assets/bible_kjv/`. The app id is `bible_kjv`.

Saved passages are stored at `/ext/apps_data/bible_kjv/collection.json`.

To rebuild the bundled pack:

```bash
python3 scripts/fetch_kjv.py --output kjv_sd/ --pack bible_kjv/assets/kjv.pack
```

The Rust prototype in `src/` can still be built with `cargo build --release`. `scripts/validate.sh` checks that build without launching it. It reads loose chapter JSON from `/ext/apps_data/kindled_spark/kjv/` (copy `kjv_sd/` there) and stores its collection at `/ext/apps_data/kindled_spark/collection.json`.

## Navigation

| Screen | Controls |
|--------|----------|
| **Book List** | Up/Down = scroll, OK = select book, Back = quit |
| **Chapter List** | D-pad = move, OK = select chapter, Back = back |
| **Verse Select** | Left/Right = switch mode (All / Range), Up/Down = adjust verse, OK = read |
| **Reader** | Up/Down = scroll line, Left/Right = page, OK short = menu, OK long = quick save, Back = back |
| **Action Menu** | Up/Down = select, OK = confirm (Save / Share NFC / Back) |

## route.bible Integration

Every saved passage generates a canonical `route.bible` URL using the KJV translation. `KJV` is the King James code on the [route.bible](https://www.route.bible/builder) launcher (the same list as BSB, ESV, and WEB). `https://route.bible/jhn.3.16?v=KJV` shows the KJV wording of John 3:16.

```
https://route.bible/jhn.3.16?v=KJV&src=flipper_bible_kjv
```

## Data Format

The bundled chapter pack is `bible_kjv/assets/kjv.pack` (magic `KJV1`, heatshrink per chapter). Saved passages are stored at `/ext/apps_data/bible_kjv/collection.json`.

## License

MIT. Copyright (c) 2026 Dylan Shade. The King James Version text is public domain.
