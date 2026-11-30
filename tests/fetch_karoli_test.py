"""Host checks for the Károli chapter pack."""

import importlib.util
import json
import struct
import subprocess
import tempfile
import unittest
from pathlib import Path


def load_fetch():
    path = Path(__file__).resolve().parents[1] / "scripts" / "fetch_karoli.py"
    spec = importlib.util.spec_from_file_location("fetch_karoli", path)
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


def write_book(directory: Path, name: str, chapters: list[list[str]]) -> None:
    lines = []
    for chapter_index, verses in enumerate(chapters, start=1):
        for verse_index, text in enumerate(verses, start=1):
            lines.append(f"{name}.{chapter_index}.{verse_index} | {text}")
    (directory / f"{name}.txt").write_text("\n".join(lines) + "\n", encoding="utf-8")


class FetchKaroliTest(unittest.TestCase):
    def test_normalize_keeps_hungarian_and_repairs_u(self):
        fetch = load_fetch()
        self.assertEqual(
            fetch.normalize_verse("Mert úgy szerette Isten e világot"),
            "Mert úgy szerette Isten e világot",
        )
        self.assertEqual(fetch.normalize_verse("\u00dbzöm őket"), "Űzöm őket")
        # A 30-glyph word of ő is 60 UTF-8 bytes and still one glyph wide each.
        wrapped = fetch.estimate_wrap_lines("ő" * 30, 1, max_chars=20)
        self.assertEqual(wrapped, 2)
        self.assertGreater(len(("ő" * 30).encode("utf-8")), 30)

    def test_pack_roundtrip_keeps_accents(self):
        fetch = load_fetch()
        heatshrink2 = importlib.import_module("heatshrink2")
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            source = root / "kg1908"
            source.mkdir()
            genesis = "Kezdetben teremté Isten az eget és a földet."
            john = "Mert úgy szerette Isten e világot, hogy az ő egyszülött Fiát adta"
            write_book(source, "Gen", [[genesis]])
            write_book(source, "John", [[john]])
            chapter_dir = root / "chapters"
            total = fetch.build_chapters(source, chapter_dir, require_canon=False)
            self.assertEqual(total, 2)
            john_json = json.loads((chapter_dir / "jhn" / "1.json").read_text(encoding="utf-8"))
            self.assertIn("úgy", john_json["verses"][0]["t"])
            self.assertIn("ő", john_json["verses"][0]["t"])

            pack_path = root / "karoli.pack"
            packed = fetch.pack_chapters(chapter_dir, pack_path, require_canon=False)
            self.assertEqual(packed, 2)
            blob = pack_path.read_bytes()
            magic, count, record_size, window, lookahead, _reserved = struct.unpack_from(
                "<4sHHBBH", blob
            )
            self.assertEqual(magic, b"KAR1")
            self.assertEqual(count, 2)
            self.assertEqual(record_size, fetch.PACK_RECORD_SIZE)
            self.assertEqual((window, lookahead), (fetch.PACK_HS_WINDOW, fetch.PACK_HS_LOOKAHEAD))

            records = []
            for index in range(count):
                start = fetch.PACK_HEADER_SIZE + index * record_size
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
                if book == 42:
                    self.assertEqual(payload["verses"][0]["t"], john)

            repo = Path(__file__).resolve().parents[1]
            binary = root / "bible-pack-test"
            subprocess.run(
                [
                    "gcc",
                    "-Wall",
                    "-Wextra",
                    "-Werror",
                    "-I",
                    str(repo / "bible_karoli"),
                    "-o",
                    str(binary),
                    str(repo / "tests" / "bible-pack" / "bible-pack-test.c"),
                    str(repo / "bible_karoli" / "bible_pack.c"),
                ],
                check=True,
            )
            subprocess.run([str(binary)], check=True)

            text_test = root / "bible-text-test"
            subprocess.run(
                [
                    "gcc",
                    "-Wall",
                    "-Wextra",
                    "-Werror",
                    "-I",
                    str(repo / "bible_karoli"),
                    "-o",
                    str(text_test),
                    str(repo / "tests" / "bible-text" / "bible-text-test.c"),
                ],
                check=True,
            )
            subprocess.run([str(text_test)], check=True)

    def test_shipped_pack_covers_the_canon(self):
        fetch = load_fetch()
        heatshrink2 = importlib.import_module("heatshrink2")
        pack_path = Path(__file__).resolve().parents[1] / "bible_karoli" / "assets" / "karoli.pack"
        blob = pack_path.read_bytes()
        self.assertLess(len(blob), 3_000_000)
        magic, count, record_size, window, lookahead, _reserved = struct.unpack_from(
            "<4sHHBBH", blob
        )
        self.assertEqual(magic, b"KAR1")
        self.assertEqual(count, sum(fetch.PACK_CHAPTER_COUNTS))
        self.assertEqual(count, 1189)
        self.assertEqual(
            (window, lookahead), (fetch.PACK_HS_WINDOW, fetch.PACK_HS_LOOKAHEAD)
        )

        directory_end = fetch.PACK_HEADER_SIZE + count * record_size
        previous = (-1, -1)
        cursor = directory_end
        decoded = {}
        wanted = {
            (0, 1),
            (16, 8),
            (18, 119),
            (39, 17),
            (42, 3),
            (42, 21),
            (43, 8),
            (43, 12),
            (61, 5),
            (63, 1),
        }
        longest_raw = 0
        for index in range(count):
            start = fetch.PACK_HEADER_SIZE + index * record_size
            book, chapter, comp_size, raw_size, data_offset = struct.unpack_from(
                "<BBHHI", blob, start
            )
            self.assertGreater(comp_size, 0)
            self.assertGreater(raw_size, 0)
            self.assertLessEqual(raw_size, 20000)
            self.assertEqual(data_offset, cursor)
            self.assertLess(previous, (book, chapter))
            previous = (book, chapter)
            cursor += comp_size
            longest_raw = max(longest_raw, raw_size)
            if (book, chapter) in wanted:
                decoded[(book, chapter)] = json.loads(
                    heatshrink2.decompress(
                        blob[data_offset : data_offset + comp_size],
                        window_sz2=window,
                        lookahead_sz2=lookahead,
                    )
                )
        self.assertEqual(cursor, len(blob))
        self.assertLessEqual(longest_raw, 20000)
        self.assertEqual(set(decoded), wanted)

        self.assertTrue(decoded[(0, 1)]["verses"][0]["t"].startswith("Kezdetben teremté"))
        self.assertEqual(len(decoded[(18, 119)]["verses"]), 176)
        matthew = decoded[(39, 17)]
        self.assertEqual(len(matthew["verses"]), 27)
        self.assertIn("bőjt", matthew["verses"][20]["t"])
        john = decoded[(42, 3)]["verses"][15]["t"]
        self.assertTrue(john.startswith("Mert úgy szerette Isten e világot"))
        self.assertIn("ő", john)
        self.assertTrue(decoded[(42, 21)]["verses"][0]["t"].startswith("Ezek után ismét megjelentette"))
        self.assertIn("hiszel", decoded[(43, 8)]["verses"][36]["t"])
        self.assertIn("Heródes", decoded[(43, 12)]["verses"][5]["t"])
        self.assertIn("Szent Lélek", decoded[(61, 5)]["verses"][6]["t"])
        self.assertEqual(len(decoded[(63, 1)]["verses"]), 15)

        longest_verse = 0
        for payload in decoded.values():
            for verse in payload["verses"]:
                self.assertLessEqual(len(verse["t"].encode("utf-8")), 639)
                longest_verse = max(longest_verse, len(verse["t"].encode("utf-8")))
                self.assertNotIn("\u00db", verse["t"])
        esther = decoded[(16, 8)]["verses"][8]["t"]
        self.assertGreater(len(esther.encode("utf-8")), 400)
        self.assertLessEqual(len(esther.encode("utf-8")), 639)
        self.assertGreater(longest_verse, 400)


if __name__ == "__main__":
    unittest.main()
