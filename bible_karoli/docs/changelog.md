# Changelog

## Bible [Karoli] 1.0

Károli edition of [Bible BSB](https://github.com/dpshde/bible-bsb) 1.2 by dpshde.

- Bundle the public-domain 1908 revised Károli (66 books, 1,189 chapters, 31,171 verses) as `assets/karoli.pack`
- App id `bible_karoli`. Saved passages at `/ext/apps_data/bible_karoli/collection.json`
- Hungarian book names and a Spleen-derived font for áéíóöőúüű
- route.bible links use `v=KAR&src=flipper_bible_karoli`

## Upstream Bible BSB

v1.2:

- Add official BSB section headers as a sticky top header with horizontal scrolling and an inverted OSIS verse badge
- Continue reading seamlessly across chapter and book boundaries with chapter title pages
- Browse books by Testament and Genre hierarchy or from the full 66-book list
- Navigate verse-by-verse with Up and Down and line-by-line with Left and Right, plus quick Go-To-Verse from the reader menu
- Resume the last-read passage automatically on launch

v1.1:

- Bundle the Berean Standard Bible chapter text inside the app
- Read chapters from the app asset pack instead of a hand-copied folder

v1.0:

- Read the Berean Standard Bible offline by book, chapter, and verse
- Save a passage on the SD card
- Share a route.bible link over NFC
