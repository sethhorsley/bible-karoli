#include "bible_books.h"
#include "bible_text.h"

#include <string.h>

/* ============================================================================
 * 22 filter options: "All" + 21 initial letters
 * ============================================================================ */
const char* BIBLE_FILTER_LABELS[BIBLE_FILTER_COUNT] = {
    "Mind", "A", "B", "C", "D", "E", "F", "G", "H", "J", "K", "L",
    "M",    "N", "P", "R", "S", "T", "Z", "1", "2", "3", "4", "5",
};

const char* BIBLE_TESTAMENT_LABELS[BIBLE_TESTAMENT_COUNT] = {
    "Ószövetség (39)",
    "Újszövetség (27)",
};

const BibleGenre BIBLE_GENRES[BIBLE_GENRE_COUNT] = {
    /* Ószövetség (0..38) */
    {"Törvény (5)", "< Törvény >", 0, 0, 4},
    {"Történet (12)", "< Történet >", 0, 5, 16},
    {"Költészet (5)", "< Költészet >", 0, 17, 21},
    {"Nagy próf. (5)", "< Nagy próf. >", 0, 22, 26},
    {"Kis próf. (12)", "< Kis próf. >", 0, 27, 38},
    /* Újszövetség (39..65) */
    {"Evangélium (4)", "< Evangélium >", 1, 39, 42},
    {"Cselek. (1)", "< Cselek. >", 1, 43, 43},
    {"Pál levelei (13)", "< Pál >", 1, 44, 56},
    {"Levelek (8)", "< Levelek >", 1, 57, 64},
    {"Jelenések (1)", "< Jelenések >", 1, 65, 65},
};

/* ============================================================================
 * OSIS book codes — 66 entries, index 0–65
 * ============================================================================ */
const char* OSIS_BOOK_CODES[BIBLE_BOOK_COUNT] = {
    "GEN", "EXO", "LEV", "NUM", "DEU", "JOS", "JDG", "RUT", "1SA", "2SA", "1KI",
    "2KI", "1CH", "2CH", "EZR", "NEH", "EST", "JOB", "PSA", "PRO", "ECC", "SNG",
    "ISA", "JER", "LAM", "EZK", "DAN", "HOS", "JOL", "AMO", "OBA", "JON", "MIC",
    "NAM", "HAB", "ZEP", "HAG", "ZEC", "MAL", "MAT", "MRK", "LUK", "JHN", "ACT",
    "ROM", "1CO", "2CO", "GAL", "EPH", "PHP", "COL", "1TH", "2TH", "1TI", "2TI",
    "TIT", "PHM", "HEB", "JAS", "1PE", "2PE", "1JN", "2JN", "3JN", "JUD", "REV",
};

/* ============================================================================
 * Book display names — 66 entries, index 0–65
 * ============================================================================ */
const char* OSIS_BOOK_NAMES[BIBLE_BOOK_COUNT] = {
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
};

/* ============================================================================
 * Chapter counts per book — 66 entries, index 0–65
 * ============================================================================ */
const uint8_t BOOK_CHAPTER_COUNTS[BIBLE_BOOK_COUNT] = {
    50, 40, 27, 36, 34, 24, 21, 4, 31, 24, 22, 25, 29, 36, 10, 13, 10, 42, 150, 31, 12, 8,
    66, 52, 5,  48, 12, 14, 3,  9, 1,  4,  7,  3,  3,  3,  2,  14, 4,  28, 16,  24, 21, 28,
    16, 16, 13, 6,  6,  4,  4,  5, 3,  6,  4,  3,  1,  13, 5,  5,  3,  5,  1,   1,  1,  22,
};

/* ============================================================================
 * Genesis max-verse table — chapters 1–10
 * ============================================================================ */
const uint8_t GENESIS_MAX_VERSES[10] = {
    31,
    25,
    24,
    26,
    32,
    22,
    24,
    22,
    29,
    32,
};

/* ============================================================================
 * Psalms max-verse table — all 150 chapters
 * ============================================================================ */
const uint8_t PSALMS_MAX_VERSES[150] = {
    6,  12, 9,  9,  13, 11, 18, 10, 21,  18, 7,  9,  6,  7,  5,  11, 15, 51, 15, 10, 14, 32,
    6,  10, 22, 12, 14, 9,  11, 13, 25,  11, 22, 23, 28, 13, 40, 23, 14, 18, 14, 12, 5,  27,
    18, 12, 10, 15, 21, 23, 21, 11, 7,   9,  24, 14, 12, 12, 18, 14, 9,  13, 12, 11, 14, 20,
    8,  36, 37, 6,  24, 20, 28, 23, 11,  13, 21, 72, 13, 20, 17, 8,  19, 13, 14, 17, 7,  19,
    53, 17, 16, 16, 5,  23, 11, 13, 12,  9,  9,  5,  8,  29, 22, 35, 45, 48, 43, 14, 31, 7,
    10, 10, 9,  8,  18, 19, 2,  29, 176, 7,  8,  9,  4,  8,  5,  6,  5,  6,  8,  8,  3,  18,
    3,  3,  21, 26, 9,  8,  24, 14, 10,  8,  12, 15, 21, 10, 20, 14, 9,  6,
};

/* ============================================================================
 * John max-verse table — all 21 chapters
 * ============================================================================ */
const uint8_t JOHN_MAX_VERSES[21] = {
    52, 25, 36, 54, 47, 71, 53, 59, 41, 42, 57, 50, 38, 31, 27, 33, 26, 40, 42, 31, 25,
};

/* ============================================================================
 * Helpers
 * ============================================================================ */

uint16_t max_verse_for_chapter(uint8_t book_idx, uint16_t chapter) {
    if(chapter == 0) {
        return 1;
    }

    if(book_idx == 0) {
        /* Genesis */
        if(chapter <= 10) {
            return GENESIS_MAX_VERSES[chapter - 1];
        }
        return 30;
    }

    if(book_idx == 18) {
        /* Psalms */
        if(chapter <= 150) {
            return PSALMS_MAX_VERSES[chapter - 1];
        }
        return 10;
    }

    if(book_idx == 42) {
        /* John */
        if(chapter <= 21) {
            return JOHN_MAX_VERSES[chapter - 1];
        }
        return 20;
    }

    /* Default fallback for all other books */
    return 40;
}

uint8_t get_filtered_books(uint8_t filter_idx, uint8_t* out_indices) {
    if(filter_idx >= BIBLE_FILTER_COUNT) {
        return 0;
    }

    /* "All" filter — return every book */
    if(filter_idx == 0) {
        for(uint8_t i = 0; i < BIBLE_BOOK_COUNT; i++) {
            out_indices[i] = i;
        }
        return BIBLE_BOOK_COUNT;
    }

    const char* filter_label = BIBLE_FILTER_LABELS[filter_idx];
    char filter_char = filter_label[0];

    uint8_t count = 0;
    for(uint8_t i = 0; i < BIBLE_BOOK_COUNT; i++) {
        /* Accents fold onto the base letter. "4" and "5" match that digit only. */
        if(bible_filter_key(OSIS_BOOK_NAMES[i]) == filter_char) {
            out_indices[count++] = i;
        }
    }

    return count;
}

uint8_t get_genres_for_testament(uint8_t testament, uint8_t* out_genre_indices) {
    if(!out_genre_indices || testament >= BIBLE_TESTAMENT_COUNT) {
        return 0;
    }

    uint8_t count = 0;
    for(uint8_t i = 0; i < BIBLE_GENRE_COUNT; i++) {
        if(BIBLE_GENRES[i].testament == testament) {
            out_genre_indices[count++] = i;
        }
    }
    return count;
}

uint8_t get_books_for_genre(uint8_t genre_idx, uint8_t* out_book_indices) {
    if(!out_book_indices || genre_idx >= BIBLE_GENRE_COUNT) {
        return 0;
    }

    uint8_t count = 0;
    uint8_t start = BIBLE_GENRES[genre_idx].start_book;
    uint8_t end = BIBLE_GENRES[genre_idx].end_book;
    for(uint8_t b = start; b <= end && b < BIBLE_BOOK_COUNT; b++) {
        out_book_indices[count++] = b;
    }
    return count;
}

uint8_t get_genre_for_book(uint8_t book_idx) {
    for(uint8_t i = 0; i < BIBLE_GENRE_COUNT; i++) {
        if(book_idx >= BIBLE_GENRES[i].start_book && book_idx <= BIBLE_GENRES[i].end_book) {
            return i;
        }
    }
    return 0;
}

bool bible_next_chapter(
    uint8_t book_idx,
    uint16_t chapter,
    uint8_t* out_book_idx,
    uint16_t* out_chapter) {
    if(!out_book_idx || !out_chapter || book_idx >= BIBLE_BOOK_COUNT || chapter == 0) {
        return false;
    }

    uint8_t max_chapter = BOOK_CHAPTER_COUNTS[book_idx];
    if(chapter < max_chapter) {
        *out_book_idx = book_idx;
        *out_chapter = chapter + 1;
        return true;
    }

    if(book_idx + 1 < BIBLE_BOOK_COUNT) {
        *out_book_idx = book_idx + 1;
        *out_chapter = 1;
        return true;
    }

    return false;
}

bool bible_prev_chapter(
    uint8_t book_idx,
    uint16_t chapter,
    uint8_t* out_book_idx,
    uint16_t* out_chapter) {
    if(!out_book_idx || !out_chapter || book_idx >= BIBLE_BOOK_COUNT || chapter == 0) {
        return false;
    }

    if(chapter > 1) {
        uint8_t max_chapter = BOOK_CHAPTER_COUNTS[book_idx];
        *out_book_idx = book_idx;
        *out_chapter = (chapter <= max_chapter) ? (chapter - 1) : max_chapter;
        return true;
    }

    if(book_idx > 0) {
        *out_book_idx = book_idx - 1;
        *out_chapter = BOOK_CHAPTER_COUNTS[book_idx - 1];
        return true;
    }

    return false;
}
