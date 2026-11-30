#!/usr/bin/env python3
"""Build the bundled Károli chapter pack from the public-domain 1908 text.

Source text
    Károli Gáspár revideált fordítása, Budapest, Brit és Külföldi
    Biblia-Társulat, 1908. Public domain. The machine-readable copy is the
    kg1908 verse files in
    https://github.com/balint-szabo-hungary/hungarian-bible-translations
    commit e02316dbc00f060b0d5c7294eb91b0cdbbdcd77b, transcribed from the
    Magyar Elektronikus Könyvtár edition http://mek.oszk.hu/00100/00161/ .
    That repository's README states the 1908 revision is közkincs (public
    domain). This is not the copyrighted 1975 Újfordítás or the 1990/2014
    Revideált Új Fordítás (RÚF).

    Seven capital Ű letters are stored in that transcription as U+00DB (Û),
    which is the Latin-2 byte for Ű read as Latin-1. They are the verb űz
    (Űzöm, Űzd, Űzzétek). This script maps that character back to Ű.

Usage:
    python3 scripts/fetch_karoli.py --output karoli_sd/ --pack bible_karoli/assets/karoli.pack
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

SOURCE_COMMIT = "e02316dbc00f060b0d5c7294eb91b0cdbbdcd77b"
SOURCE_ZIP_URL = (
    "https://github.com/balint-szabo-hungary/hungarian-bible-translations/archive/"
    f"{SOURCE_COMMIT}.zip"
)
SOURCE_PAGE = "http://mek.oszk.hu/00100/00161/"
HTTP_HEADERS = {
    "User-Agent": "bible-karoli-fetch/1.0",
    "Accept": "*/*",
}

# (source book id, OSIS code). Index is the pack key.
CANON = (
    ("Gen", "GEN"),
    ("Exod", "EXO"),
    ("Lev", "LEV"),
    ("Num", "NUM"),
    ("Deut", "DEU"),
    ("Josh", "JOS"),
    ("Judg", "JDG"),
    ("Ruth", "RUT"),
    ("1Sam", "1SA"),
    ("2Sam", "2SA"),
    ("1Kgs", "1KI"),
    ("2Kgs", "2KI"),
    ("1Chr", "1CH"),
    ("2Chr", "2CH"),
    ("Ezra", "EZR"),
    ("Neh", "NEH"),
    ("Esth", "EST"),
    ("Job", "JOB"),
    ("Ps", "PSA"),
    ("Prov", "PRO"),
    ("Eccl", "ECC"),
    ("Song", "SNG"),
    ("Isa", "ISA"),
    ("Jer", "JER"),
    ("Lam", "LAM"),
    ("Ezek", "EZK"),
    ("Dan", "DAN"),
    ("Hos", "HOS"),
    ("Joel", "JOL"),
    ("Amos", "AMO"),
    ("Obad", "OBA"),
    ("Jonah", "JON"),
    ("Mic", "MIC"),
    ("Nah", "NAM"),
    ("Hab", "HAB"),
    ("Zeph", "ZEP"),
    ("Hag", "HAG"),
    ("Zech", "ZEC"),
    ("Mal", "MAL"),
    ("Matt", "MAT"),
    ("Mark", "MRK"),
    ("Luke", "LUK"),
    ("John", "JHN"),
    ("Acts", "ACT"),
    ("Rom", "ROM"),
    ("1Cor", "1CO"),
    ("2Cor", "2CO"),
    ("Gal", "GAL"),
    ("Eph", "EPH"),
    ("Phil", "PHP"),
    ("Col", "COL"),
    ("1Thess", "1TH"),
    ("2Thess", "2TH"),
    ("1Tim", "1TI"),
    ("2Tim", "2TI"),
    ("Titus", "TIT"),
    ("Phlm", "PHM"),
    ("Heb", "HEB"),
    ("Jas", "JAS"),
    ("1Pet", "1PE"),
    ("2Pet", "2PE"),
    ("1John", "1JN"),
    ("2John", "2JN"),
    ("3John", "3JN"),
    ("Jude", "JUD"),
    ("Rev", "REV"),
)

PACK_BOOK_CODES = tuple(code for _name, code in CANON)

PACK_CHAPTER_COUNTS = (
    50, 40, 27, 36, 34, 24, 21, 4, 31, 24, 22, 25, 29, 36, 10, 13, 10, 42, 150, 31, 12, 8,
    66, 52, 5, 48, 12, 14, 3, 9, 1, 4, 7, 3, 3, 3, 2, 14, 4, 28, 16, 24, 21, 28,
    16, 16, 13, 6, 6, 4, 4, 5, 3, 6, 4, 3, 1, 13, 5, 5, 3, 5, 1, 1, 1, 22,
)

# Verse totals for this transcription of the 1908 revision. 3 John has 15
# verses (the KJV has 14). John 21:1, Acts 12:6, and Acts 15:18 are present.
EXPECTED_VERSE_COUNTS = (
    1533, 1213, 859, 1288, 959, 658, 618, 85, 811, 695, 817, 719, 942, 822, 280, 406, 167,
    1070, 2527, 915, 222, 117, 1291, 1364, 154, 1273, 357, 197, 73, 146, 21, 48, 105, 47,
    56, 53, 38, 211, 55, 1071, 678, 1152, 880, 1006, 433, 437, 256, 149, 155, 104, 95, 89,
    47, 113, 83, 46, 25, 303, 108, 105, 61, 105, 13, 15, 25, 405,
)

PACK_MAGIC = b"KAR1"
PACK_RECORD_SIZE = 10
PACK_HEADER_SIZE = 12
PACK_HS_WINDOW = 11
PACK_HS_LOOKAHEAD = 4
PACK_MAX_RAW = 20_000
PACK_MAX_VERSE = 639
PACK_MAX_LINES = 928  # Psalm 119 wraps to 854 lines at 20 glyphs
PACK_LINE_CHARS = 20

HUNGARIAN = set("áéíóöőúüűÁÉÍÓÖŐÚÜŰ")
_LINE = re.compile(r"^([A-Za-z0-9]+)\.(\d+)\.(\d+) \| (.*)$")
_WHITESPACE = re.compile(r"\s+")


def _open_url(url: str):
    import ssl

    req = urllib.request.Request(url, headers=HTTP_HEADERS)
    try:
        return urllib.request.urlopen(req, timeout=180)
    except urllib.error.URLError:
        ctx = ssl._create_unverified_context()
        return urllib.request.urlopen(req, timeout=180, context=ctx)


def normalize_verse(text: str, where: str = "verse") -> str:
    """Keep Hungarian letters. Fold the one known Ű mis-encoding."""
    text = text.replace("\u00db", "\u0170")  # Û -> Ű
    text = (
        text.replace("\u2019", "'")
        .replace("\u2018", "'")
        .replace("\u201c", '"')
        .replace("\u201d", '"')
        .replace("\u201e", '"')
        .replace("\u2014", "-")
        .replace("\u2013", "-")
        .replace("\u2026", "...")
        .replace("\u00a0", " ")
    )
    text = _WHITESPACE.sub(" ", text).strip()
    if not text:
        raise ValueError(f"{where} is empty")
    bad = sorted({c for c in text if ord(c) > 127 and c not in HUNGARIAN})
    if bad:
        shown = ", ".join(f"U+{ord(c):04X} {c}" for c in bad)
        raise ValueError(f"{where} has characters outside the Hungarian set: {shown}")
    encoded = text.encode("utf-8")
    if len(encoded) > PACK_MAX_VERSE:
        raise ValueError(
            f"{where} is {len(encoded)} UTF-8 bytes ({len(text)} glyphs); "
            f"loader limit is {PACK_MAX_VERSE}"
        )
    return text


def estimate_wrap_lines(text: str, verse_number: int, max_chars: int = PACK_LINE_CHARS) -> int:
    """Line count of bible_word_wrap. Width is glyphs, not UTF-8 bytes."""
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


def _load_books(source_dir: Path) -> dict:
    books: dict = {}
    for path in sorted(source_dir.glob("*.txt")):
        for raw in path.read_text(encoding="utf-8").splitlines():
            if not raw.strip():
                continue
            match = _LINE.match(raw)
            if not match:
                raise ValueError(f"bad line in {path.name}: {raw[:80]}")
            name, chapter_s, verse_s, text = match.groups()
            chapter = int(chapter_s)
            verse = int(verse_s)
            chapters = books.setdefault(name, {})
            verses = chapters.setdefault(chapter, {})
            if verse in verses:
                raise ValueError(f"duplicate {name} {chapter}:{verse}")
            verses[verse] = text
    return books


def build_chapters(source_dir: Path, output_dir: Path, require_canon: bool = True) -> int:
    """Write <osis>/<chapter>.json from a kg1908 directory."""
    books = _load_books(source_dir)
    known = {name: code for name, code in CANON}
    unknown = sorted(set(books) - set(known))
    if unknown:
        raise ValueError(f"unknown books: {unknown}")
    if require_canon:
        missing = [name for name, _code in CANON if name not in books]
        if missing:
            raise ValueError(f"missing books: {missing}")
        if len(EXPECTED_VERSE_COUNTS) != 66:
            raise RuntimeError("verse-count table must cover 66 books")
    for index, (name, _code) in enumerate(CANON):
        if name not in books:
            continue
        expected_chapters = PACK_CHAPTER_COUNTS[index]
        got_chapters = books[name]
        if require_canon and sorted(got_chapters) != list(range(1, expected_chapters + 1)):
            raise ValueError(
                f"{name} chapters are {sorted(got_chapters)[:6]}..., expected 1..{expected_chapters}"
            )
        verse_total = 0
        for chapter, verses in got_chapters.items():
            numbers = sorted(verses)
            if numbers != list(range(1, len(numbers) + 1)):
                raise ValueError(f"{name} {chapter} verses are not 1..{len(numbers)}")
            verse_total += len(numbers)
            lines = 0
            for number in numbers:
                verses[number] = normalize_verse(verses[number], f"{name} {chapter}:{number}")
                lines += estimate_wrap_lines(verses[number], number)
            if lines > PACK_MAX_LINES:
                raise ValueError(
                    f"{name} {chapter} wraps to {lines} lines; loader cap is {PACK_MAX_LINES}"
                )
        if require_canon and verse_total != EXPECTED_VERSE_COUNTS[index]:
            raise ValueError(
                f"{name} has {verse_total} verses, this versification has "
                f"{EXPECTED_VERSE_COUNTS[index]}"
            )
    if require_canon:
        _check_landmarks(books)

    if output_dir.exists():
        shutil.rmtree(output_dir)
    written = 0
    for name, _code in CANON:
        if name not in books:
            continue
        code = known[name].lower()
        for chapter in sorted(books[name]):
            verses = books[name][chapter]
            numbers = sorted(verses)
            payload = {
                "verses": [{"n": number, "t": verses[number]} for number in numbers]
            }
            book_dir = output_dir / code
            book_dir.mkdir(parents=True, exist_ok=True)
            raw = json.dumps(payload, ensure_ascii=False, separators=(",", ":")).encode("utf-8")
            if len(raw) > PACK_MAX_RAW:
                raise ValueError(f"{name} {chapter} JSON is {len(raw)} bytes; limit is {PACK_MAX_RAW}")
            (book_dir / f"{chapter}.json").write_bytes(raw)
            written += 1
    return written


def _check_landmarks(books: dict) -> None:
    gen = books["Gen"][1][1]
    if not gen.startswith("Kezdetben teremté Isten az eget"):
        raise ValueError(f"Genesis 1:1 is not the 1908 Károli wording: {gen}")
    john = books["John"][3][16]
    if not john.startswith("Mert úgy szerette Isten e világot"):
        raise ValueError(f"John 3:16 is not the 1908 Károli wording: {john}")
    appearance = books["John"][21][1]
    if "Tibériás" not in appearance:
        raise ValueError(f"John 21:1 is missing the Sea of Tiberias: {appearance}")
    if "Heródes" not in books["Acts"][12][6]:
        raise ValueError("Acts 12:6 does not mention Heródes")
    if not books["Acts"][15][18].startswith("Tudja az Isten"):
        raise ValueError("Acts 15:18 is not the 1908 wording")
    if len(books["Ps"][119]) != 176:
        raise ValueError("Psalm 119 does not have 176 verses")
    if len(books["3John"][1]) != 15:
        raise ValueError("3 John does not have 15 verses in this versification")
    if len(books["Matt"][17]) != 27 or "bőjt" not in books["Matt"][17][21]:
        raise ValueError("Matthew 17:21 is missing")
    if "hiszel" not in books["Acts"][8][37]:
        raise ValueError("Acts 8:37 is missing")
    if "Szent Lélek" not in books["1John"][5][7]:
        raise ValueError("1 John 5:7 is missing")
    if "\u0151" not in john or "\u0171" not in books["Num"][5][3]:
        raise ValueError("accent check failed: expected ő in John 3:16 and ű in Numbers 5:3")


def download_source_tree(destination: Path) -> Path:
    with _open_url(SOURCE_ZIP_URL) as resp:
        raw = resp.read()
    destination.mkdir(parents=True, exist_ok=True)
    with zipfile.ZipFile(io.BytesIO(raw)) as archive:
        archive.extractall(destination)
    matches = [path for path in destination.rglob("kg1908") if path.is_dir()]
    if len(matches) != 1:
        raise RuntimeError(f"expected one kg1908 directory, found {len(matches)}")
    return matches[0]


def pack_chapters(chapter_dir: Path, pack_path: Path, require_canon: bool = True) -> int:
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
    offset = PACK_HEADER_SIZE + len(ordered) * PACK_RECORD_SIZE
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
    zip_path.parent.mkdir(parents=True, exist_ok=True)
    count = 0
    with zipfile.ZipFile(zip_path, "w", compression=zipfile.ZIP_DEFLATED) as archive:
        for path in sorted(chapter_dir.rglob("*.json")):
            rel = path.relative_to(chapter_dir).as_posix()
            archive.write(path, f"karoli/{rel}")
            count += 1
    return count


def _resolve_input(path: Path) -> Path:
    if path.is_dir():
        if path.name == "kg1908":
            return path
        matches = [item for item in path.rglob("kg1908") if item.is_dir()]
        if len(matches) == 1:
            return matches[0]
        if any(path.glob("*.txt")):
            return path
    if path.suffix == ".zip" and path.is_file():
        tmp = Path(tempfile.mkdtemp(prefix="karoli-src-"))
        with zipfile.ZipFile(path) as archive:
            archive.extractall(tmp)
        matches = [item for item in tmp.rglob("kg1908") if item.is_dir()]
        if len(matches) != 1:
            raise ValueError(f"{path} does not contain a kg1908 directory")
        return matches[0]
    raise ValueError(f"--input must be a kg1908 directory or zip, got {path}")


def main():
    parser = argparse.ArgumentParser(description="Build the Károli chapter pack for Bible [Karoli]")
    parser.add_argument("--input", type=Path, help="kg1908 directory or source zip")
    parser.add_argument("--output", type=Path, default=Path("karoli_sd"), help="Output directory")
    parser.add_argument("--pack-dir", type=Path, help="Pack this existing chapter directory")
    parser.add_argument("--pack", type=Path, help="Write bible_karoli/assets/karoli.pack")
    parser.add_argument("--zip", type=Path, help="Also write a zip of karoli/<book>/<chapter>.json")
    args = parser.parse_args()

    chapter_dir = args.pack_dir
    if chapter_dir is None:
        if args.input:
            source = _resolve_input(args.input)
        else:
            source = download_source_tree(Path(tempfile.mkdtemp(prefix="karoli-src-")))
        total = build_chapters(source, args.output, require_canon=True)
        chapter_dir = args.output
        print(f"Done. Wrote {total} chapter files to {args.output}")
        print(f"Source: {SOURCE_PAGE}")
        print(f"Files: {SOURCE_ZIP_URL}")

    if args.pack:
        packed = pack_chapters(chapter_dir, args.pack)
        print(f"Wrote {packed} chapters to {args.pack} ({args.pack.stat().st_size} bytes)")
    if args.zip:
        zipped = write_release_zip(chapter_dir, args.zip)
        print(f"Wrote {zipped} chapter files to {args.zip}")


if __name__ == "__main__":
    main()
