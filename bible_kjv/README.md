# Bible KJV

Read the King James Version on Flipper Zero. The chapter text is bundled with the app, so reading works with no network connection and no extra download.

This is a KJV edition of [Bible BSB](https://github.com/dpshde/bible-bsb) by dpshde. The app id is `bible_kjv`.

## How to read

Open the app from Apps, then Media.

- Browse all 66 books directly or switch to Testament and Genre browsing with Left and Right
- In the reader, Up and Down jump between verses, and Left and Right scroll line by line
- Continue past the end or start of a chapter to step seamlessly into the next or previous chapter and book
- OK opens the next screen. In the reader, a short press opens the action menu (including Go-To-Verse, Save, and NFC Share) and a long press quick-saves the current verse
- Back returns to the previous screen

Saved passages are stored at /ext/apps_data/bible_kjv/collection.json.

The chapter pack is installed to /ext/apps_assets/bible_kjv/kjv.pack.

## Sharing

The reader menu can share the open passage as a route.bible link over NFC. Links use `v=KJV` and `src=flipper_bible_kjv`.

## Text

Public-domain King James Version (1769), packed by `scripts/fetch_kjv.py` from [aruljohn/Bible-kjv](https://github.com/aruljohn/Bible-kjv) commit `a9aa4e55afbb3e095f57e4b14cd1f22c5ee8d7c9`. Verse numbers follow that source, including Matthew 17:21, Acts 8:37, and 1 John 5:7. Chapter summaries, psalm superscriptions, and italic markup are not in the source. The pack stores plain ASCII.

## License

This app is MIT licensed. Copyright (c) 2026 Dylan Shade. The King James Version text is public domain.

## Support

[Ko-fi](https://ko-fi.com/dpshade)
