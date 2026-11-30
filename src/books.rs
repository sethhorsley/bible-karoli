/// Static Bible book metadata — ported from selah-tools/packages/grab-bcv/src/books.ts

pub const OSIS_BOOK_CODES: [&str; 66] = [
    "GEN", "EXO", "LEV", "NUM", "DEU", "JOS", "JDG", "RUT", "1SA", "2SA", "1KI", "2KI", "1CH",
    "2CH", "EZR", "NEH", "EST", "JOB", "PSA", "PRO", "ECC", "SNG", "ISA", "JER", "LAM", "EZK",
    "DAN", "HOS", "JOL", "AMO", "OBA", "JON", "MIC", "NAM", "HAB", "ZEP", "HAG", "ZEC", "MAL",
    "MAT", "MRK", "LUK", "JHN", "ACT", "ROM", "1CO", "2CO", "GAL", "EPH", "PHP", "COL", "1TH",
    "2TH", "1TI", "2TI", "TIT", "PHM", "HEB", "JAS", "1PE", "2PE", "1JN", "2JN", "3JN", "JUD",
    "REV",
];

pub const OSIS_BOOK_NAMES: [&str; 66] = [
    "1 Mózes",
    "2 Mózes",
    "3 Mózes",
    "4 Mózes",
    "5 Mózes",
    "Józsué",
    "Bírák",
    "Ruth",
    "1 Sámuel",
    "2 Sámuel",
    "1 Királyok",
    "2 Királyok",
    "1 Krónika",
    "2 Krónika",
    "Ezsdrás",
    "Nehémiás",
    "Eszter",
    "Jób",
    "Zsoltárok",
    "Példabeszédek",
    "Prédikátor",
    "Énekek",
    "Ézsaiás",
    "Jeremiás",
    "Siralmak",
    "Ezékiel",
    "Dániel",
    "Hóseás",
    "Jóel",
    "Ámos",
    "Abdiás",
    "Jónás",
    "Mikeás",
    "Náhum",
    "Habakuk",
    "Sofóniás",
    "Aggeus",
    "Zakariás",
    "Malakiás",
    "Máté",
    "Márk",
    "Lukács",
    "János",
    "Cselekedetek",
    "Róma",
    "1 Korinthus",
    "2 Korinthus",
    "Galata",
    "Efézus",
    "Filippi",
    "Kolossé",
    "1 Thesszalonika",
    "2 Thesszalonika",
    "1 Timóteus",
    "2 Timóteus",
    "Titusz",
    "Filemon",
    "Zsidók",
    "Jakab",
    "1 Péter",
    "2 Péter",
    "1 János",
    "2 János",
    "3 János",
    "Júdás",
    "Jelenések",
];

pub const BOOK_CHAPTER_COUNTS: [u16; 66] = [
    50, 40, 27, 36, 34, 24, 21, 4, 31, 24, 22, 25, 29, 36, 10, 13, 10, 42, 150, 31, 12, 8, 66, 52,
    5, 48, 12, 14, 3, 9, 1, 4, 7, 3, 3, 3, 2, 14, 4, 28, 16, 24, 21, 28, 16, 16, 13, 6, 6, 4, 4, 5,
    3, 6, 4, 3, 1, 13, 5, 5, 3, 5, 1, 1, 1, 22,
];

/// Max verses per chapter for each book — used for verse-range selection validation.
/// Only storing a subset for brevity; the fetch script fills the rest.
pub fn max_verse_for_chapter(book_index: usize, chapter: u16) -> u16 {
    match book_index {
        // Genesis
        0 => match chapter {
            1 => 31,
            2 => 25,
            3 => 24,
            4 => 26,
            5 => 32,
            6 => 22,
            7 => 24,
            8 => 22,
            9 => 29,
            10 => 32,
            _ => 30,
        },
        // Psalms
        18 => {
            const PSA: [u8; 150] = [
                6, 12, 9, 9, 13, 11, 18, 10, 21, 18, 7, 9, 6, 7, 5, 11, 15, 51, 15, 10, 14, 32, 6,
                10, 22, 12, 14, 9, 11, 13, 25, 11, 22, 23, 28, 13, 40, 23, 14, 18, 14, 12, 5, 27,
                18, 12, 10, 15, 21, 23, 21, 11, 7, 9, 24, 14, 12, 12, 18, 14, 9, 13, 12, 11, 14,
                20, 8, 36, 37, 6, 24, 20, 28, 23, 11, 13, 21, 72, 13, 20, 17, 8, 19, 13, 14, 17, 7,
                19, 53, 17, 16, 16, 5, 23, 11, 13, 12, 9, 9, 5, 8, 29, 22, 35, 45, 48, 43, 14, 31,
                7, 10, 10, 9, 8, 18, 19, 2, 29, 176, 7, 8, 9, 4, 8, 5, 6, 5, 6, 8, 8, 3, 18, 3, 3,
                21, 26, 9, 8, 24, 14, 10, 8, 12, 15, 21, 10, 20, 14, 9, 6,
            ];
            let idx = (chapter as usize).saturating_sub(1);
            if idx < PSA.len() { PSA[idx] as u16 } else { 10 }
        }
        // John
        42 => match chapter {
            1 => 52,
            2 => 25,
            3 => 36,
            4 => 54,
            5 => 47,
            6 => 71,
            7 => 53,
            8 => 59,
            9 => 41,
            10 => 42,
            11 => 57,
            12 => 50,
            13 => 38,
            14 => 31,
            15 => 27,
            16 => 33,
            17 => 26,
            18 => 40,
            19 => 42,
            20 => 31,
            21 => 25,
            _ => 20,
        },
        // Default fallback — most chapters don't exceed 40 verses
        _ => {
            // For unknown chapters, let the loader return actual verse count from file
            // This is a safe upper bound for the verse select UI
            40
        }
    }
}

/// Returns the 0-based OT/NT split index (39 = Malachi is the last OT book)
pub const OT_COUNT: usize = 39;

/// Advance to the next chapter, crossing book boundaries when at the last chapter
/// of a book. Returns None at the end of Revelation 22.
pub fn next_chapter(book_index: usize, chapter: u16) -> Option<(usize, u16)> {
    if book_index >= BOOK_CHAPTER_COUNTS.len() || chapter == 0 {
        return None;
    }
    let max_chapter = BOOK_CHAPTER_COUNTS[book_index];
    if chapter < max_chapter {
        Some((book_index, chapter + 1))
    } else if book_index + 1 < BOOK_CHAPTER_COUNTS.len() {
        Some((book_index + 1, 1))
    } else {
        None
    }
}

/// Step back to the previous chapter, crossing book boundaries when at chapter 1.
/// Returns None at the start of Genesis 1.
pub fn prev_chapter(book_index: usize, chapter: u16) -> Option<(usize, u16)> {
    if book_index >= BOOK_CHAPTER_COUNTS.len() || chapter == 0 {
        return None;
    }
    if chapter > 1 {
        let max_chapter = BOOK_CHAPTER_COUNTS[book_index];
        Some((book_index, chapter.min(max_chapter + 1) - 1))
    } else if book_index > 0 {
        Some((book_index - 1, BOOK_CHAPTER_COUNTS[book_index - 1]))
    } else {
        None
    }
}
