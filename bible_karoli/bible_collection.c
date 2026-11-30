#include "bible_collection.h"

#include <string.h>

/* One passage JSON object is a few hundred bytes. 1024 leaves room for a
 * split key at the edge of a read without holding the whole file. */
#define COLLECTION_WINDOW     1024
#define COLLECTION_READ_LIMIT (64 * 1024)
#define COLLECTION_KEY_TAIL   64

static int32_t find_key_value(
    const uint8_t* data,
    size_t len,
    size_t start,
    const char* key,
    bool* out_is_string) {
    size_t key_len = strlen(key);
    size_t i = start;

    while(i + key_len + 3 < len) {
        if(data[i] == '"' && memcmp(&data[i + 1], key, key_len) == 0 &&
           data[i + 1 + key_len] == '"') {
            i += key_len + 2;
            while(i < len && (data[i] == ':' || data[i] == ' ' || data[i] == '\t' ||
                              data[i] == '\n' || data[i] == '\r')) {
                i++;
            }
            if(i >= len) return -1;

            if(data[i] == '"') {
                *out_is_string = true;
                return (int32_t)(i + 1);
            }
            *out_is_string = false;
            return (int32_t)i;
        }
        i++;
    }
    return -1;
}

static void extract_string_value(
    const uint8_t* data,
    size_t len,
    int32_t val_start,
    char* out,
    size_t out_len) {
    if(!out || out_len == 0) return;
    out[0] = '\0';
    if(val_start < 0 || (size_t)val_start >= len) return;
    size_t i = (size_t)val_start;
    size_t j = 0;
    while(i < len && data[i] != '"') {
        if(j + 1 < out_len) {
            out[j++] = (char)data[i];
        }
        i++;
    }
    if(j < out_len) {
        out[j] = '\0';
    }
}

static uint16_t extract_u16_value(const uint8_t* data, size_t len, int32_t val_start) {
    if(val_start < 0 || (size_t)val_start >= len) return 0;
    uint16_t n = 0;
    size_t i = (size_t)val_start;
    while(i < len && data[i] >= '0' && data[i] <= '9') {
        n = (uint16_t)(n * 10 + (data[i] - '0'));
        i++;
    }
    return n;
}

/* note is the last field. The entry is complete once its string and the
 * following object close are both in the window. */
static bool entry_end(const uint8_t* data, size_t len, int32_t note_start, size_t* out_end) {
    if(note_start < 0 || (size_t)note_start >= len) return false;
    size_t i = (size_t)note_start;
    while(i < len && data[i] != '"') i++;
    if(i >= len) return false;
    i++;
    while(i < len && data[i] != '}') i++;
    if(i >= len) return false;
    *out_end = i + 1;
    return true;
}

static void slide(uint8_t* window, size_t* len, size_t drop) {
    if(drop == 0 || drop > *len) return;
    memmove(window, window + drop, *len - drop);
    *len -= drop;
}

static bool fill_window(
    uint8_t* window,
    size_t* len,
    size_t* total_read,
    bool* eof,
    BibleByteSource read,
    void* ctx) {
    if(*eof || *len >= COLLECTION_WINDOW) return true;
    size_t n = read(ctx, window + *len, COLLECTION_WINDOW - *len);
    if(n == 0) {
        *eof = true;
        return true;
    }
    *total_read += n;
    *len += n;
    return *total_read <= COLLECTION_READ_LIMIT;
}

bool bible_collection_load_from(BibleAppState* state, BibleByteSource read, void* ctx) {
    furi_check(state);
    furi_check(read);

    state->collection_count = 0;

    uint8_t window[COLLECTION_WINDOW];
    size_t len = 0;
    size_t total_read = 0;
    bool eof = false;

    for(;;) {
        if(!fill_window(window, &len, &total_read, &eof, read, ctx)) {
            state->collection_count = 0;
            state->collection_loaded = false;
            return false;
        }

        bool is_string = false;
        int32_t ref_start = find_key_value(window, len, 0, "scripture_ref", &is_string);
        if(ref_start < 0) {
            if(eof) break;
            if(len > COLLECTION_KEY_TAIL) {
                slide(window, &len, len - COLLECTION_KEY_TAIL);
            }
            continue;
        }

        int32_t note_start = find_key_value(window, len, (size_t)ref_start, "note", &is_string);
        size_t entry_close = 0;
        if(note_start < 0 || !entry_end(window, len, note_start, &entry_close)) {
            size_t obj = (size_t)ref_start;
            while(obj > 0 && window[obj] != '{') obj--;
            if(obj > 0) slide(window, &len, obj);
            if(eof || len >= COLLECTION_WINDOW) {
                state->collection_count = 0;
                state->collection_loaded = false;
                return false;
            }
            continue;
        }

        if(state->collection_count >= BIBLE_MAX_COLLECTION) {
            state->collection_count = 0;
            state->collection_loaded = false;
            return false;
        }
        if(!bible_collection_ensure(state, (uint16_t)(state->collection_count + 1)) ||
           !state->collection) {
            state->collection_count = 0;
            state->collection_loaded = false;
            return false;
        }

        BibleCollectionEntry* e = &state->collection[state->collection_count];
        memset(e, 0, sizeof(*e));
        extract_string_value(window, len, ref_start, e->scripture_ref, sizeof(e->scripture_ref));

        int32_t display_ref_start =
            find_key_value(window, len, (size_t)ref_start, "scripture_display_ref", &is_string);
        if(display_ref_start >= 0) {
            extract_string_value(
                window,
                len,
                display_ref_start,
                e->scripture_display_ref,
                sizeof(e->scripture_display_ref));
        }

        int32_t trans_start =
            find_key_value(window, len, (size_t)ref_start, "scripture_translation", &is_string);
        if(trans_start >= 0) {
            extract_string_value(
                window, len, trans_start, e->scripture_translation, sizeof(e->scripture_translation));
        }

        int32_t book_idx_start =
            find_key_value(window, len, (size_t)ref_start, "book_index", &is_string);
        e->book_index = (uint8_t)extract_u16_value(window, len, book_idx_start);

        int32_t chapter_start = find_key_value(window, len, (size_t)ref_start, "chapter", &is_string);
        e->chapter = extract_u16_value(window, len, chapter_start);

        int32_t start_verse_start =
            find_key_value(window, len, (size_t)ref_start, "start_verse", &is_string);
        e->start_verse = extract_u16_value(window, len, start_verse_start);

        int32_t end_verse_start =
            find_key_value(window, len, (size_t)ref_start, "end_verse", &is_string);
        e->end_verse = extract_u16_value(window, len, end_verse_start);

        int32_t captured_start =
            find_key_value(window, len, (size_t)ref_start, "captured_at", &is_string);
        if(captured_start >= 0) {
            extract_string_value(
                window, len, captured_start, e->captured_at, sizeof(e->captured_at));
        }

        extract_string_value(window, len, note_start, e->note, sizeof(e->note));

        state->collection_count++;
        slide(window, &len, entry_close);
    }

    state->collection_loaded = true;
    return true;
}
