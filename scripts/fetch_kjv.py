#!/usr/bin/env python3
"""Build the bundled KJV chapter pack from the public-domain King James text.

Source: https://github.com/aruljohn/Bible-kjv
Commit: a9aa4e55afbb3e095f57e4b14cd1f22c5ee8d7c9
The King James Version (1769) is public domain. That repository's MIT license
covers its JSON layout; this script keeps the verse text and drops the layout.

Usage:
    python3 scripts/fetch_kjv.py --output kjv_sd/ --pack bible_kjv/assets/kjv.pack
    python3 scripts/fetch_kjv.py --input /path/to/Bible-kjv --output kjv_sd/

What the pack keeps:
    One JSON object per chapter, {"verses":[{"n":1,"t":"..."}, ...]}.
    Verse numbers follow this source. They match the common printed KJV:
    psalm superscriptions are not numbered (Psalm 51:1 is "Have mercy..."),
    and verses many modern translations omit are present (Matthew 17:21,
    Acts 8:37, 1 John 5:7). 3 John has 14 verses. Psalm 119 has 176.

What the pack drops or rewrites:
    Chapter summaries and psalm superscriptions are not in the source, so the
    pack has no "h" headings.
    Translator-supplied italics are not marked in the source. Those words are
    kept as ordinary text. The Flipper reader is plain ASCII.
    Curly apostrophes and similar punctuation are folded to ASCII. A space
    before punctuation (a common italics-stripping scar) is removed.
    Any other non-ASCII character fails the build. The Flipper font would
    not draw it.
"""

import argparse
import io
import json
import re
import shutil
import struct
import tempfile
import urllib.request
import zipfile
from pathlib import Path

KJV_COMMIT = "a9aa4e55afbb3e095f57e4b14cd1f22c5ee8d7c9"
KJV_ZIP_URL = f"https://github.com/aruljohn/Bible-kjv/archive/{KJV_COMMIT}.zip"
HTTP_HEADERS = {
    "User-Agent": "bible-kjv-fetch/1.0",
    "Accept": "*/*",
}

# (English book name, OSIS code). Index is the pack key.
# Same order as bible_kjv/bible_books.c OSIS_BOOK_CODES.
CANON = (
    ("Genesis", "GEN"),
    ("Exodus", "EXO"),
    ("Leviticus", "LEV"),
    ("Numbers", "NUM"),
    ("Deuteronomy", "DEU"),
    ("Joshua", "JOS"),
    ("Judges", "JDG"),
    ("Ruth", "RUT"),
    ("1 Samuel", "1SA"),
    ("2 Samuel", "2SA"),
    ("1 Kings", "1KI"),
    ("2 Kings", "2KI"),
    ("1 Chronicles", "1CH"),
    ("2 Chronicles", "2CH"),
    ("Ezra", "EZR"),
    ("Nehemiah", "NEH"),
    ("Esther", "EST"),
    ("Job", "JOB"),
    ("Psalms", "PSA"),
    ("Proverbs", "PRO"),
    ("Ecclesiastes", "ECC"),
    ("Song of Solomon", "SNG"),
    ("Isaiah", "ISA"),
    ("Jeremiah", "JER"),
    ("Lamentations", "LAM"),
    ("Ezekiel", "EZK"),
    ("Daniel", "DAN"),
    ("Hosea", "HOS"),
    ("Joel", "JOL"),
    ("Amos", "AMO"),
    ("Obadiah", "OBA"),
    ("Jonah", "JON"),
    ("Micah", "MIC"),
    ("Nahum", "NAM"),
    ("Habakkuk", "HAB"),
    ("Zephaniah", "ZEP"),
    ("Haggai", "HAG"),
    ("Zechariah", "ZEC"),
    ("Malachi", "MAL"),
    ("Matthew", "MAT"),
    ("Mark", "MRK"),
    ("Luke", "LUK"),
    ("John", "JHN"),
    ("Acts", "ACT"),
    ("Romans", "ROM"),
    ("1 Corinthians", "1CO"),
    ("2 Corinthians", "2CO"),
    ("Galatians", "GAL"),
    ("Ephesians", "EPH"),
    ("Philippians", "PHP"),
    ("Colossians", "COL"),
    ("1 Thessalonians", "1TH"),
    ("2 Thessalonians", "2TH"),
    ("1 Timothy", "1TI"),
    ("2 Timothy", "2TI"),
    ("Titus", "TIT"),
    ("Philemon", "PHM"),
    ("Hebrews", "HEB"),
    ("James", "JAS"),
    ("1 Peter", "1PE"),
    ("2 Peter", "2PE"),
    ("1 John", "1JN"),
    ("2 John", "2JN"),
    ("3 John", "3JN"),
    ("Jude", "JUD"),
    ("Revelation", "REV"),
)

PACK_BOOK_CODES = tuple(code for _name, code in CANON)

# Chapter counts, same order as PACK_BOOK_CODES / BOOK_CHAPTER_COUNTS.
PACK_CHAPTER_COUNTS = (
    50, 40, 27, 36, 34, 24, 21, 4, 31, 24, 22, 25, 29, 36, 10, 13, 10, 42, 150, 31, 12, 8,
    66, 52, 5, 48, 12, 14, 3, 9, 1, 4, 7, 3, 3, 3, 2, 14, 4, 28, 16, 24, 21, 28,
    16, 16, 13, 6, 6, 4, 4, 5, 3, 6, 4, 3, 1, 13, 5, 5, 3, 5, 1, 1, 1, 22,
)

# Must match bible_kjv/bible_pack.h and bible_state.h.
# Window 11 / lookahead 4 is the size/RAM tradeoff inherited from the BSB pack.
PACK_MAGIC = b"KJV1"
PACK_RECORD_SIZE = 10
PACK_HEADER_SIZE = 12
PACK_HS_WINDOW = 11
PACK_HS_LOOKAHEAD = 4
PACK_MAX_RAW = 20_000  # BIBLE_MAX_FILE_SIZE
PACK_MAX_VERSE = 639  # text_buf[640], one byte reserved for NUL
PACK_MAX_LINES = 832  # BIBLE_MAX_LINES; Psalm 119 wraps to 801
PACK_LINE_CHARS = 20  # BIBLE_MAX_CHARS_PER_LINE

_SPACE_BEFORE_PUNCT = re.compile(r"[ \t]+([,.;:!?])")
_WHITESPACE = re.compile(r"\s+")


def _open_url(url: str):
    import ssl

    req = urllib.request.Request(url, headers=HTTP_HEADERS)
    try:
        return urllib.request.urlopen(req, timeout=120)
    except urllib.error.URLError:
        ctx = ssl._create_unverified_context()
        return urllib.request.urlopen(req, timeout=120, context=ctx)


def normalize_verse(text: str, where: str = "verse") -> str:
    """Fold the verse to plain ASCII the Flipper font can draw."""
    text = (
        text.replace("\u2019", "'")
        .replace("\u2018", "'")
        .replace("\u201c", '"')
        .replace("\u201d", '"')
        .replace("\u2014", "-")
        .replace("\u2013", "-")
        .replace("\u2026", "...")
        .replace("\u00c6", "AE")
        .replace("\u00e6", "ae")
        .replace("\u00a0", " ")
    )
    text = _SPACE_BEFORE_PUNCT.sub(r"\1", text)
    text = _WHITESPACE.sub(" ", text).strip()
    if not text:
        raise ValueError(f"{where} is empty")
    bad = sorted({c for c in text if ord(c) > 127})
    if bad:
        shown = ", ".join(f"U+{ord(c):04X}" for c in bad)
        raise ValueError(f"{where} still has non-ASCII characters: {shown}")
    if len(text) > PACK_MAX_VERSE:
        raise ValueError(f"{where} is {len(text)} bytes; loader limit is {PACK_MAX_VERSE}")
    return text


def estimate_wrap_lines(text: str, verse_number: int, max_chars: int = PACK_LINE_CHARS) -> int:
    """Line count of bible_word_wrap for one verse. Used to guard BIBLE_MAX_LINES."""
    prefix = f"{verse_number} "
    prefix_len = min(len(prefix), 7)
    budget = max_chars - prefix_len if max_chars > prefix_len else 1
    current_len = 0
    lines = 0
    i = 0
    n = len(text)
    while i < n and text[i] in " \t\n\r":
        i += 1
    while i < n:
        word_len = 0
        while i < n and text[i] not in " \t\n\r":
            if word_len < 60:
                word_len += 1
            i += 1
        taken = 0
        while taken < word_len:
            piece = word_len - taken
            if piece > budget:
                piece = budget
            if piece == 0:
                piece = 1
            if current_len > 0 and current_len + 1 + piece > budget:
                lines += 1
                current_len = 0
                budget = max_chars
                continue
            if current_len > 0 and current_len + 1 < 60:
                current_len += 1
            room = 60 - 1 - current_len
            if piece > room:
                piece = room
            if piece == 0:
                break
            current_len += piece
            taken += piece
        while i < n and text[i] in " \t\n\r":
            i += 1
    if current_len > 0:
        lines += 1
    return lines


def _load_books(source_dir: Path) -> dict[str, list[list[str]]]:
    books: dict[str, list[list[str]]] = {}
    for path in sorted(source_dir.rglob("*.json")):
        if path.name == "Books.json":
            continue
        doc = json.loads(path.read_text(encoding="utf-8"))
        if not isinstance(doc, dict) or "book" not in doc or "chapters" not in doc:
            continue
        name = str(doc["book"])
        if name in books:
            raise ValueError(f"duplicate book {name} in {path}")
        chapters: list[list[str]] = []
        for chapter in doc["chapters"]:
            verses_out: list[str] = []
            seen = set()
            numbered = []
            for verse in chapter["verses"]:
                number = int(verse["verse"])
                if number in seen:
                    raise ValueError(f"duplicate verse {name} {chapter.get('chapter')}:{number}")
                seen.add(number)
                numbered.append((number, str(verse["text"])))
            numbered.sort()
            expected = list(range(1, len(numbered) + 1))
            got = [number for number, _text in numbered]
            label = f"{name} {chapter.get('chapter')}"
            if got != expected:
                raise ValueError(f"{label} verses are {got[:8]}..., expected 1..{len(numbered)}")
            for number, text in numbered:
                verses_out.append(normalize_verse(text, f"{label}:{number}"))
            chapters.append(verses_out)
        books[name] = chapters
    return books


def build_chapters(source_dir: Path, output_dir: Path, require_canon: bool = True) -> int:
    """Write kjv/<osis>/<chapter>.json from an aruljohn/Bible-kjv tree."""
    books = _load_books(source_dir)
    known = {name: code for name, code in CANON}
    unknown = sorted(set(books) - set(known))
    if unknown:
        raise ValueError(f"unknown books: {unknown}")

    if require_canon:
        missing = [name for name, _code in CANON if name not in books]
        if missing:
            raise ValueError(f"missing books: {missing}")
        for index, (name, _code) in enumerate(CANON):
            expected = PACK_CHAPTER_COUNTS[index]
            got = len(books[name])
            if got != expected:
                raise ValueError(f"{name} has {got} chapters, expected {expected}")
            for chapter_index, verses in enumerate(books[name], start=1):
                if not verses:
                    raise ValueError(f"{name} {chapter_index} has no verses")
                lines = 0
                for verse_number, text in enumerate(verses, start=1):
                    lines += estimate_wrap_lines(text, verse_number)
                if lines > PACK_MAX_LINES:
                    raise ValueError(
                        f"{name} {chapter_index} wraps to {lines} lines; "
                        f"loader cap is {PACK_MAX_LINES}"
                    )

    if output_dir.exists():
        shutil.rmtree(output_dir)

    written = 0
    names = [name for name, _code in CANON if name in books]
    for name in names:
        code = known[name].lower()
        for chapter_index, verses in enumerate(books[name], start=1):
            payload = {
                "verses": [{"n": number, "t": text} for number, text in enumerate(verses, start=1)]
            }
            book_dir = output_dir / code
            book_dir.mkdir(parents=True, exist_ok=True)
            (book_dir / f"{chapter_index}.json").write_text(
                json.dumps(payload, ensure_ascii=False, separators=(",", ":")),
                encoding="utf-8",
            )
            written += 1
    return written


def download_kjv_tree(destination: Path) -> Path:
    """Download the pinned Bible-kjv archive and return the extracted root."""
    with _open_url(KJV_ZIP_URL) as resp:
        raw = resp.read()
    destination.mkdir(parents=True, exist_ok=True)
    with zipfile.ZipFile(io.BytesIO(raw)) as archive:
        archive.extractall(destination)
    matches = [path for path in destination.rglob("Books.json")]
    if len(matches) != 1:
        raise RuntimeError(f"expected one Books.json in the KJV archive, found {len(matches)}")
    return matches[0].parent


def pack_chapters(chapter_dir: Path, pack_path: Path, require_canon: bool = True) -> int:
    """Write the heatshrink chapter pack the app bundles as assets/kjv.pack.

    Each chapter is an independent heatshrink stream so the Flipper can decode
    one chapter without holding the rest of the Bible in RAM.
    """
    import heatshrink2

    if len(PACK_BOOK_CODES) != 66 or len(PACK_CHAPTER_COUNTS) != 66:
        raise RuntimeError("pack book table must cover the 66-book canon")

    code_to_index = {code.lower(): index for index, code in enumerate(PACK_BOOK_CODES)}
    expected = {
        (index, chapter)
        for index, count in enumerate(PACK_CHAPTER_COUNTS)
        for chapter in range(1, count + 1)
    }
    found = {}
    for path in sorted(chapter_dir.rglob("*.json")):
        code = path.parent.name.lower()
        if code not in code_to_index:
            raise ValueError(f"unknown book directory {path.parent.name}")
        book = code_to_index[code]
        chapter = int(path.stem)
        key = (book, chapter)
        if key in found:
            raise ValueError(f"duplicate chapter {path}")
        raw = path.read_bytes()
        if len(raw) > PACK_MAX_RAW:
            raise ValueError(f"{path} is {len(raw)} bytes; loader limit is {PACK_MAX_RAW}")
        compressed = heatshrink2.compress(
            raw, window_sz2=PACK_HS_WINDOW, lookahead_sz2=PACK_HS_LOOKAHEAD
        )
        if len(compressed) > 65535:
            raise ValueError(f"{path} did not compress under the record size limit")
        found[key] = (compressed, len(raw))

    if require_canon:
        missing = expected - found.keys()
        extra = found.keys() - expected
        if missing or extra:
            raise ValueError(f"chapter set mismatch: missing {len(missing)} extra {len(extra)}")

    ordered = sorted(found)
    directory_end = PACK_HEADER_SIZE + len(ordered) * PACK_RECORD_SIZE
    offset = directory_end
    records = []
    payloads = []
    for book, chapter in ordered:
        compressed, raw_size = found[(book, chapter)]
        records.append(struct.pack("<BBHHI", book, chapter, len(compressed), raw_size, offset))
        payloads.append(compressed)
        offset += len(compressed)

    header = struct.pack(
        "<4sHHBBH",
        PACK_MAGIC,
        len(ordered),
        PACK_RECORD_SIZE,
        PACK_HS_WINDOW,
        PACK_HS_LOOKAHEAD,
        0,
    )
    pack_path.parent.mkdir(parents=True, exist_ok=True)
    pack_path.write_bytes(header + b"".join(records) + b"".join(payloads))
    return len(ordered)


def write_release_zip(chapter_dir: Path, zip_path: Path) -> int:
    """Pack chapter files as kjv/<book>/<chapter>.json."""
    zip_path.parent.mkdir(parents=True, exist_ok=True)
    count = 0
    with zipfile.ZipFile(zip_path, "w", compression=zipfile.ZIP_DEFLATED) as archive:
        for path in sorted(chapter_dir.rglob("*.json")):
            rel = path.relative_to(chapter_dir).as_posix()
            archive.write(path, f"kjv/{rel}")
            count += 1
    return count


def _resolve_input(path: Path) -> Path:
    if path.is_dir():
        return path
    if path.suffix == ".zip" and path.is_file():
        tmp = Path(tempfile.mkdtemp(prefix="kjv-src-"))
        with zipfile.ZipFile(path) as archive:
            archive.extractall(tmp)
        matches = list(tmp.rglob("Books.json"))
        if len(matches) != 1:
            books = [item for item in tmp.rglob("*.json") if item.name != "Books.json"]
            if not books:
                raise ValueError(f"{path} does not contain KJV book JSON")
            return books[0].parent
        return matches[0].parent
    raise ValueError(f"--input must be a Bible-kjv directory or zip, got {path}")


def main():
    parser = argparse.ArgumentParser(description="Build KJV chapter files for Bible [KJV]")
    parser.add_argument(
        "--input",
        type=Path,
        help="Bible-kjv directory or zip. Defaults to the pinned GitHub archive.",
    )
    parser.add_argument("--output", type=Path, default=Path("kjv_sd"), help="Output directory")
    parser.add_argument(
        "--pack-dir",
        type=Path,
        help="Pack this existing chapter directory instead of building one",
    )
    parser.add_argument(
        "--pack",
        type=Path,
        help="Write the bundled heatshrink pack (bible_kjv/assets/kjv.pack)",
    )
    parser.add_argument(
        "--zip",
        type=Path,
        help="Also write a zip of kjv/<book>/<chapter>.json",
    )
    args = parser.parse_args()

    chapter_dir = args.pack_dir
    if chapter_dir is None:
        if args.input:
            source = _resolve_input(args.input)
        else:
            source = download_kjv_tree(Path(tempfile.mkdtemp(prefix="kjv-src-")))
        total = build_chapters(source, args.output, require_canon=True)
        chapter_dir = args.output
        print(f"Done. Wrote {total} chapter files to {args.output}")
        print(f"Source: {KJV_ZIP_URL}")

    if args.pack:
        packed = pack_chapters(chapter_dir, args.pack)
        print(f"Wrote {packed} chapters to {args.pack} ({args.pack.stat().st_size} bytes)")
    if args.zip:
        zipped = write_release_zip(chapter_dir, args.zip)
        print(f"Wrote {zipped} chapter files to {args.zip}")


if __name__ == "__main__":
    main()
