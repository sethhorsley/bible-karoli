# Bible Károli

Read the 1908 revised Károli Bible on Flipper Zero. The chapter text is bundled with the app, so reading works with no network connection and no extra download.

This is a Károli edition of [Bible BSB](https://github.com/dpshde/bible-bsb) by dpshde. The app id is `bible_karoli`.

## How to read

Close qFlipper, then from this directory:

```bash
ufbt launch
```

Open the app from Apps, then Media.

- Browse all 66 books directly or switch to Testament and Genre browsing with Left and Right
- In the reader, Up and Down scroll a line, and Left and Right move a page
- Continue past the end or start of a chapter to step into the next or previous chapter and book
- OK opens the next screen. In the reader, a short press opens the action menu and a long press quick-saves the current verse
- Back returns to the previous screen

Book names are Hungarian (`1 Mózes`, `Máté`, `János`, `Zsoltárok`). The reader font includes áéíóöőúüű.

Saved passages are stored at /ext/apps_data/bible_karoli/collection.json.

The chapter pack is installed to /ext/apps_assets/bible_karoli/karoli.pack.

## Sharing

The reader menu can share the open passage as a route.bible link over NFC. Links use `v=KAR` and `src=flipper_bible_karoli`. route.bible does not host a Károli preview; `KAR` is the BibleGateway code for this public-domain text.

## Text

Public-domain Revideált Károli (1908), packed by `scripts/fetch_karoli.py` from the kg1908 files in balint-szabo-hungary/hungarian-bible-translations commit `e02316dbc00f060b0d5c7294eb91b0cdbbdcd77b`, transcribed from MEK 00161. 66 books, 1,189 chapters, 31,171 verses. Not the 1990 RÚF.

## License

This app is MIT licensed. Copyright (c) 2026 Dylan Shade and Seth Horsley. The 1908 Károli text is public domain. The reader font is derived from Spleen (BSD-2-Clause).

## Support

[Ko-fi](https://ko-fi.com/dpshade)
