"""Host checks for the KJV chapter pack layout."""

import importlib.util
import json
import struct
import subprocess
import tempfile
import unittest
import zipfile
from pathlib import Path


def load_fetch_kjv():
    path = Path(__file__).resolve().parents[1] / "scripts" / "fetch_kjv.py"
    spec = importlib.util.spec_from_file_location("fetch_kjv", path)
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


def write_book(directory: Path, name: str, chapters: list[list[str]]) -> None:
    filename = name.replace(" ", "") + ".json"
    payload = {
        "book": name,
        "chapters": [
            {
                "chapter": str(index),
                "verses": [
                    {"verse": str(verse_index), "text": text}
                    for verse_index, text in enumerate(verses, start=1)
                ],
            }
            for index, verses in enumerate(chapters, start=1)
        ],
    }
    (directory / filename).write_text(json.dumps(payload), encoding="utf-8")


class FetchKjvTest(unittest.TestCase):
    def test_normalize_verse_folds_ascii(self):
        fetch_kjv = load_fetch_kjv()
        self.assertEqual(
            fetch_kjv.normalize_verse("dust thou art , and unto dust"),
            "dust thou art, and unto dust",
        )
        self.assertEqual(fetch_kjv.normalize_verse("Noah\u2019s wife"), "Noah's wife")
        self.assertEqual(fetch_kjv.normalize_verse("C\u00e6sar"), "Caesar")

    def test_release_zip_uses_kjv_layout(self):
        fetch_kjv = load_fetch_kjv()
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            source = root / "src"
            source.mkdir()
            write_book(
                source,
                "Genesis",
                [["In the beginning God created the heaven and the earth."]],
            )
            write_book(source, "John", [["For God so loved the world"]])
            chapter_dir = root / "chapters"
            total = fetch_kjv.build_chapters(source, chapter_dir, require_canon=False)
            self.assertEqual(total, 2)
            self.assertTrue((chapter_dir / "gen" / "1.json").is_file())
            self.assertTrue((chapter_dir / "jhn" / "1.json").is_file())
            john = json.loads((chapter_dir / "jhn" / "1.json").read_text(encoding="utf-8"))
            self.assertEqual(john["verses"][0]["t"], "For God so loved the world")

            zip_path = root / "kjv-data-v1.zip"
            zipped = fetch_kjv.write_release_zip(chapter_dir, zip_path)
            self.assertEqual(zipped, 2)
            with zipfile.ZipFile(zip_path) as archive:
                names = set(archive.namelist())
            self.assertEqual(names, {"kjv/gen/1.json", "kjv/jhn/1.json"})

    def test_pack_roundtrip_and_c_finder(self):
        fetch_kjv = load_fetch_kjv()
        heatshrink2 = importlib.import_module("heatshrink2")
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            source = root / "src"
            source.mkdir()
            genesis = "In the beginning God created the heaven and the earth."
            john = "For God so loved the world, that he gave his only begotten Son"
            write_book(source, "John", [[john]])
            write_book(source, "Genesis", [[genesis]])
            chapter_dir = root / "chapters"
            fetch_kjv.build_chapters(source, chapter_dir, require_canon=False)
            pack_path = root / "kjv.pack"
            packed = fetch_kjv.pack_chapters(chapter_dir, pack_path, require_canon=False)
            self.assertEqual(packed, 2)

            blob = pack_path.read_bytes()
            magic, count, record_size, window, lookahead, _reserved = struct.unpack_from(
                "<4sHHBBH", blob
            )
            self.assertEqual(magic, b"KJV1")
            self.assertEqual(count, 2)
            self.assertEqual(record_size, fetch_kjv.PACK_RECORD_SIZE)
            self.assertEqual(window, fetch_kjv.PACK_HS_WINDOW)
            self.assertEqual(lookahead, fetch_kjv.PACK_HS_LOOKAHEAD)

            records = []
            for index in range(count):
                start = fetch_kjv.PACK_HEADER_SIZE + index * record_size
                book, chapter, comp_size, raw_size, data_offset = struct.unpack_from(
                    "<BBHHI", blob, start
                )
                records.append((book, chapter, comp_size, raw_size, data_offset))
            self.assertEqual([record[0:2] for record in records], [(0, 1), (42, 1)])

            for book, _chapter, comp_size, raw_size, data_offset in records:
                decoded = heatshrink2.decompress(
                    blob[data_offset : data_offset + comp_size],
                    window_sz2=window,
                    lookahead_sz2=lookahead,
                )
                self.assertEqual(len(decoded), raw_size)
                payload = json.loads(decoded)
                if book == 0:
                    self.assertEqual(payload["verses"][0]["t"], genesis)
                else:
                    self.assertEqual(payload["verses"][0]["t"], john)

            binary = root / "bible-pack-test"
            repo = Path(__file__).resolve().parents[1]
            subprocess.run(
                [
                    "gcc",
                    "-Wall",
                    "-Wextra",
                    "-Werror",
                    "-I",
                    str(repo / "bible_kjv"),
                    "-o",
                    str(binary),
                    str(repo / "tests" / "bible-pack" / "bible-pack-test.c"),
                    str(repo / "bible_kjv" / "bible_pack.c"),
                ],
                check=True,
            )
            subprocess.run([str(binary)], check=True)

    def test_shipped_pack_covers_the_canon(self):
        fetch_kjv = load_fetch_kjv()
        heatshrink2 = importlib.import_module("heatshrink2")
        pack_path = Path(__file__).resolve().parents[1] / "bible_kjv" / "assets" / "kjv.pack"
        blob = pack_path.read_bytes()
        self.assertLess(len(blob), 3_000_000)
        magic, count, record_size, window, lookahead, _reserved = struct.unpack_from(
            "<4sHHBBH", blob
        )
        self.assertEqual(magic, b"KJV1")
        self.assertEqual(count, sum(fetch_kjv.PACK_CHAPTER_COUNTS))
        self.assertEqual(count, 1189)
        self.assertEqual(record_size, fetch_kjv.PACK_RECORD_SIZE)
        self.assertEqual(
            (window, lookahead), (fetch_kjv.PACK_HS_WINDOW, fetch_kjv.PACK_HS_LOOKAHEAD)
        )

        directory_end = fetch_kjv.PACK_HEADER_SIZE + count * record_size
        previous = (-1, -1)
        cursor = directory_end
        decoded = {}
        wanted = {(0, 1), (18, 119), (39, 17), (42, 3), (43, 8), (61, 5), (63, 1), (65, 22)}
        for index in range(count):
            start = fetch_kjv.PACK_HEADER_SIZE + index * record_size
            book, chapter, comp_size, raw_size, data_offset = struct.unpack_from(
                "<BBHHI", blob, start
            )
            self.assertGreater(comp_size, 0)
            self.assertGreater(raw_size, 0)
            self.assertLessEqual(raw_size, 20000)
            self.assertEqual(data_offset, cursor)
            self.assertLessEqual(data_offset + comp_size, len(blob))
            self.assertLess(previous, (book, chapter))
            previous = (book, chapter)
            cursor += comp_size
            if (book, chapter) in wanted:
                decoded[(book, chapter)] = json.loads(
                    heatshrink2.decompress(
                        blob[data_offset : data_offset + comp_size],
                        window_sz2=window,
                        lookahead_sz2=lookahead,
                    )
                )
        self.assertEqual(cursor, len(blob))
        self.assertEqual(set(decoded), wanted)

        genesis = decoded[(0, 1)]
        self.assertTrue(genesis["verses"][0]["t"].startswith("In the beginning"))
        self.assertIn("the heaven and the earth", genesis["verses"][0]["t"])

        psalm = decoded[(18, 119)]
        self.assertEqual(len(psalm["verses"]), 176)

        matthew = decoded[(39, 17)]
        self.assertEqual(len(matthew["verses"]), 27)
        self.assertIn("fasting", matthew["verses"][20]["t"])

        john = decoded[(42, 3)]
        self.assertIn("begotten", john["verses"][15]["t"])
        self.assertIn("loved", john["verses"][15]["t"])

        acts = decoded[(43, 8)]
        self.assertIn("Philip", acts["verses"][36]["t"])

        first_john = decoded[(61, 5)]
        self.assertIn("Holy Ghost", first_john["verses"][6]["t"])

        third_john = decoded[(63, 1)]
        self.assertEqual(len(third_john["verses"]), 14)

        for payload in decoded.values():
            for verse in payload["verses"]:
                self.assertTrue(verse["t"].isascii())
                self.assertNotIn("Heb.", verse["t"])


if __name__ == "__main__":
    unittest.main()
