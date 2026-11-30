# Bible Károli

Flipper Zero app for reading and saving the Hungarian Károli Bible offline.

This is a Károli edition of [Bible BSB](https://github.com/dpshde/bible-bsb) by [dpshde](https://github.com/dpshde) (Dylan Shade). The app code stays under the original MIT license. The King James port this edition was branched from is [bible-kjv](https://github.com/sethhorsley/bible-kjv).

[![Support on Ko-fi](https://ko-fi.com/img/githubbutton_sm.svg)](https://ko-fi.com/dpshade)

- `bible_karoli/` is the C app that ships. Build it with ufbt from that directory. The app id is `bible_karoli`.
- `src/` is the Rust prototype. Build it with `cargo build --release`. `scripts/validate.sh` checks that build. The package name is still `kindled_spark`. It reads Károli chapter JSON and shares `v=KAR` links. Its canvas still uses the firmware's built-in font, so accents are drawn by the C app.
- `garmin/` is still the upstream Berean Standard Bible watch app. It was not converted.

## Screens

The screenshots show the reader layout. `reader.png` was captured on the upstream app, so that frame still shows the previous wording of John 3.

<p align="center">
  <img src="screenshots/books.png" width="384" alt="Book list">
  <img src="screenshots/chapters.png" width="384" alt="Chapter list">
</p>
<p align="center">
  <img src="screenshots/verses.png" width="384" alt="Verse select">
  <img src="screenshots/reader.png" width="384" alt="Reader">
</p>

## Features

- **Offline Károli reading** — Browse all 66 books by chapter and verse range. The chapter text is bundled with the app.
- **Passage / verse-range support** — Read a full chapter or select a start/end verse range.
- **Save to collection** — Save passages on the SD card.
- **Share via NFC** — Generate a `route.bible` URL and write it to a Flipper `.nfc` file.
- **Paginated reader** — Word-wrapped text with Up/Down line scrolling and Left/Right page navigation.

## Text

The bundled pack is the public-domain 1908 revised Károli (*Károli Gáspár revideált fordítása*, Budapest, Brit és Külföldi Biblia-Társulat). It is not the copyrighted 1975 Újfordítás or the 1990/2014 Revideált Új Fordítás (RÚF).

`scripts/fetch_karoli.py` builds `bible_karoli/assets/karoli.pack` from the `kg1908` verse files in [balint-szabo-hungary/hungarian-bible-translations](https://github.com/balint-szabo-hungary/hungarian-bible-translations) commit `e02316dbc00f060b0d5c7294eb91b0cdbbdcd77b`. That repository says the 1908 text is közkincs (public domain) and names the transcription source as the Magyar Elektronikus Könyvtár edition [MEK 00161](http://mek.oszk.hu/00100/00161/). Crosswire distributes the same revision as the HunKar module, marked Public Domain, under the title *Revideált Károli Biblia 1908*.

Checked against that versification:

- 66 books, 1,189 chapters, 31,171 verses. Verse numbers are contiguous in every chapter.
- Genesis 1:1 is "Kezdetben teremté Isten az eget és a földet." John 3:16 is "Mert úgy szerette Isten e világot..."
- John 21:1, Acts 12:6, and Acts 15:18 are present. Matthew 17:21, Acts 8:37, and 1 John 5:7 are present. Psalm 119 has 176 verses. 3 John has 15 (the KJV has 14).
- Section titles and cross-reference notes are not in the pack.
- Seven capital Ű letters in the transcription were stored as U+00DB (Û), the Latin-2 byte for Ű read as Latin-1 (`Űzöm`, `Űzd`, `Űzzétek`). The fetch script maps them back to Ű.
- The longest verse is Esther 8:9, 424 glyphs and 465 UTF-8 bytes. The loader verse buffer is 640 bytes. The largest chapter JSON is Psalm 119 at about 17KB, under the 20KB loader cap. At 20 glyphs per line, Psalm 119 wraps to 854 lines. The line cap is 928.

## Hungarian on the Flipper

The firmware draws UTF-8 (`canvas_draw_str` calls `u8g2_DrawUTF8`), but the built-in fonts have no áéíóöőúüű. This app embeds a 6×12 subset of [Spleen](https://github.com/fcambus/spleen) (BSD-2-Clause, Frederic Cambus) plus double-acute ő ű Ő Ű drawn on the o/u diaeresis glyphs. Advance is 6px, so a line holds 20 glyphs. The font is about 1.2KB.

Verse lines are stored as ISO-8859-2 so one byte is one glyph. That keeps the 928-line buffer the same size as the ASCII build. The pack itself is UTF-8. Wrapping counts glyphs and never splits a multi-byte character. Each line is expanded back to UTF-8 when it is drawn.

The launcher name is `Bible [Karoli]` because the firmware menu uses the built-in ASCII font. Inside the app the book names are Hungarian (`1 Mózes`, `Máté`, `János`, `Zsoltárok`).

## Installation

Close qFlipper first. It holds the USB serial port, and `ufbt launch` cannot flash while that port is open.

```bash
cd bible_karoli && ufbt launch
```

`ufbt` (without `launch`) writes `bible_karoli/dist/bible_karoli.fap`. The chapter text is bundled via `fap_file_assets` and is installed to `/ext/apps_assets/bible_karoli/`. Saved passages are stored at `/ext/apps_data/bible_karoli/collection.json`.

To rebuild the bundled pack:

```bash
python3 scripts/fetch_karoli.py --output karoli_sd/ --pack bible_karoli/assets/karoli.pack
```

The Rust prototype reads loose chapter JSON from `/ext/apps_data/kindled_spark/karoli/` (copy `karoli_sd/` there) and stores its collection at `/ext/apps_data/kindled_spark/collection.json`.

## Navigation

| Screen | Controls |
|--------|----------|
| **Book list** | Up/Down = scroll, OK = select book, Back = quit |
| **Chapter list** | D-pad = move, OK = select chapter, Back = back |
| **Verse select** | Left/Right = switch mode, Up/Down = adjust verse, OK = read |
| **Reader** | Up/Down = scroll line, Left/Right = page, OK short = menu, OK long = quick save, Back = back |
| **Action menu** | Up/Down = select, OK = confirm (Mentés / NFC megosztás / Vers) |

## route.bible

Shared links use the BibleGateway code `KAR` for the Hungarian Károli text:

```
https://route.bible/jhn.3.16?v=KAR&src=flipper_bible_karoli
```

route.bible hosts a preview for `v=KJV` and `v=WEB`. Checked on 30 November 2026, `https://www.route.bible/jhn.3.16?v=KAR` does not: the page says preview text is not available, the same response as an unrecognized code (`v=HUN`, `v=KAROLI`, `v=KG`, and `v=HUNKAR` behave the same way). `KAR` is still the code BibleGateway uses for this public-domain Károli text, so the link names the translation for apps that understand it. The passage itself is in the path either way.

## Data format

The bundled chapter pack is `bible_karoli/assets/karoli.pack` (magic `KAR1`, heatshrink per chapter). Saved passages are stored at `/ext/apps_data/bible_karoli/collection.json`.

## License

MIT. Copyright (c) 2026 Dylan Shade and Seth Horsley. The 1908 Károli text is public domain. The reader font is derived from Spleen, BSD-2-Clause; see `fonts/LICENSE.spleen`.
