#include "bible_storage.h"
#include "bible_renderer.h"
#include "bible_loader.h"
#include "bible_books.h"
#include "bible_time.h"
#include "bible_json_writer.h"
#include "bible_collection.h"

#include <furi.h>
#include <furi_hal_rtc.h>
#include <storage/storage.h>
#include <string.h>

#define COLLECTION_PATH APP_DATA_PATH("collection.json")
#define LAST_READ_PATH  APP_DATA_PATH("last_read.bin")
#define LAST_READ_MAGIC 0xB5

static void bible_stamp_now(char* out, size_t out_len) {
    DateTime dt = {0};
    furi_hal_rtc_get_datetime(&dt);
    if(!bible_format_iso8601(
           out, out_len, dt.year, dt.month, dt.day, dt.hour, dt.minute, dt.second)) {
        if(out && out_len > 0) {
            out[0] = '\0';
        }
    }
}

static size_t collection_file_sink(void* ctx, const uint8_t* data, size_t len) {
    return storage_file_write((File*)ctx, data, len);
}

/* Close and free `file` when non-NULL, then release RECORD_STORAGE.
 * Call only after furi_record_open(RECORD_STORAGE) succeeded. */
static void bible_close_storage_file(File* file) {
    if(file) {
        storage_file_close(file);
        storage_file_free(file);
    }
    furi_record_close(RECORD_STORAGE);
}

/* ============================================================================
 * Collection JSON write — streaming writer
 * ============================================================================ */

bool bible_storage_save_collection(const BibleAppState* state) {
    furi_check(state);

    if(state->collection_count > 0 && state->collection == NULL) {
        return false;
    }

    Storage* storage = furi_record_open(RECORD_STORAGE);
    if(!storage) {
        return false;
    }

    File* file = storage_file_alloc(storage);
    if(!file) {
        furi_record_close(RECORD_STORAGE);
        return false;
    }

    bool opened = storage_file_open(file, COLLECTION_PATH, FSAM_WRITE, FSOM_OPEN_ALWAYS);
    if(!opened) {
        bible_close_storage_file(file);
        return false;
    }

    storage_file_truncate(file);

    BibleJsonWriter w;
    bible_json_writer_init(&w, collection_file_sink, file);

    bible_json_writer_push_str(&w, "{\"version\":\"kindled-flipper-v2\",\"passages\":[");
    for(uint8_t i = 0; i < state->collection_count; i++) {
        if(i > 0) {
            bible_json_writer_push_str(&w, ",");
        }
        const BibleCollectionEntry* e = &state->collection[i];
        bible_json_writer_push_str(&w, "{\"scripture_ref\":\"");
        bible_json_writer_push_escaped(&w, e->scripture_ref);
        bible_json_writer_push_str(&w, "\",\"scripture_display_ref\":\"");
        bible_json_writer_push_escaped(&w, e->scripture_display_ref);
        bible_json_writer_push_str(&w, "\",\"scripture_translation\":\"");
        bible_json_writer_push_escaped(&w, e->scripture_translation);
        bible_json_writer_push_str(&w, "\",\"book_index\":");
        bible_json_writer_push_u16(&w, e->book_index);
        bible_json_writer_push_str(&w, ",\"chapter\":");
        bible_json_writer_push_u16(&w, e->chapter);
        bible_json_writer_push_str(&w, ",\"start_verse\":");
        bible_json_writer_push_u16(&w, e->start_verse);
        bible_json_writer_push_str(&w, ",\"end_verse\":");
        bible_json_writer_push_u16(&w, e->end_verse);
        bible_json_writer_push_str(&w, ",\"captured_at\":\"");
        bible_json_writer_push_escaped(&w, e->captured_at);
        bible_json_writer_push_str(&w, "\",\"note\":\"");
        bible_json_writer_push_escaped(&w, e->note);
        bible_json_writer_push_str(&w, "\"}");
    }
    bible_json_writer_push_str(&w, "]}");

    bool ok = bible_json_writer_finish(&w);

    bible_close_storage_file(file);

    return ok;
}

/* ============================================================================
 * Collection JSON read — stream the whole file the writer is allowed to save
 * ============================================================================ */

typedef struct {
    File* file;
} CollectionReadCtx;

static size_t collection_file_source(void* ctx, uint8_t* dst, size_t max_n) {
    CollectionReadCtx* read_ctx = ctx;
    return storage_file_read(read_ctx->file, dst, max_n);
}

bool bible_storage_load_collection(BibleAppState* state) {
    furi_check(state);

    Storage* storage = furi_record_open(RECORD_STORAGE);
    if(!storage) {
        bible_toast_set(&state->toast, "OOM");
        return false;
    }

    File* file = storage_file_alloc(storage);
    if(!file) {
        furi_record_close(RECORD_STORAGE);
        bible_toast_set(&state->toast, "OOM");
        return false;
    }

    bool opened = storage_file_open(file, COLLECTION_PATH, FSAM_READ, FSOM_OPEN_EXISTING);

    if(!opened) {
        bible_close_storage_file(file);
        /* File doesn't exist yet — not an error, just empty collection */
        state->collection_count = 0;
        state->collection_loaded = true;
        return true;
    }

    CollectionReadCtx read_ctx = {.file = file};
    bool ok = bible_collection_load_from(state, collection_file_source, &read_ctx);
    bible_close_storage_file(file);
    if(!ok) {
        bible_toast_set(&state->toast, "OOM");
        return false;
    }
    return true;
}

/* ============================================================================
 * save_passage — full defrag / load / check / write / reload / toast flow
 * ============================================================================ */

static void build_canonical_ref(const BiblePassage* passage, char* out, size_t out_len) {
    const char* osis = OSIS_BOOK_CODES[passage->book_index];
    if(passage->start_verse > 0 && passage->end_verse > passage->start_verse) {
        snprintf(
            out,
            out_len,
            "%s.%u.%u-%s.%u.%u",
            osis,
            (unsigned int)passage->chapter,
            (unsigned int)passage->start_verse,
            osis,
            (unsigned int)passage->chapter,
            (unsigned int)passage->end_verse);
    } else if(passage->start_verse > 0) {
        snprintf(
            out,
            out_len,
            "%s.%u.%u",
            osis,
            (unsigned int)passage->chapter,
            (unsigned int)passage->start_verse);
    } else {
        /* All verses: canonical ref has no verse number */
        snprintf(out, out_len, "%s.%u", osis, (unsigned int)passage->chapter);
    }
}

static void build_display_ref(const BiblePassage* passage, char* out, size_t out_len) {
    const char* book_name = OSIS_BOOK_NAMES[passage->book_index];
    if(passage->start_verse > 0 && passage->end_verse > passage->start_verse) {
        snprintf(
            out,
            out_len,
            "%s %u:%u-%u",
            book_name,
            (unsigned int)passage->chapter,
            (unsigned int)passage->start_verse,
            (unsigned int)passage->end_verse);
    } else if(passage->start_verse > 0) {
        snprintf(
            out,
            out_len,
            "%s %u:%u",
            book_name,
            (unsigned int)passage->chapter,
            (unsigned int)passage->start_verse);
    } else {
        snprintf(out, out_len, "%s %u", book_name, (unsigned int)passage->chapter);
    }
}

/* Reload full chapter display lines for the current passage metadata.
 * Used after heap-defrag operations during save. */
static bool bible_reload_passage_lines(BibleAppState* state) {
    state->line_count = 0;
    return bible_load_chapter(state->passage.book_index, state->passage.chapter, 0, 0, state);
}

/* Restore the reader after a save-path detour.
 * If the reload already toasted "OOM", keep that instead of hiding it. */
static void bible_finish_with_toast(BibleAppState* state, uint16_t saved_scroll, const char* msg) {
    bool reloaded = bible_reload_passage_lines(state);
    state->scroll_offset = saved_scroll;
    if(reloaded || !bible_toast_active(&state->toast)) {
        bible_toast_set(&state->toast, msg);
    }
}

void bible_save_passage(BibleAppState* state) {
    furi_check(state);

    if(state->passage.verse_count == 0) {
        bible_toast_set(&state->toast, "Nincs ige");
        return;
    }

    /* 1. Save scroll offset so we can restore it */
    uint16_t saved_scroll = state->scroll_offset;

    /* 2. Clear lines (heap defrag) */
    state->line_count = 0;

    /* 3. Load collection from SD if not already loaded */
    if(!state->collection_loaded) {
        if(!bible_storage_load_collection(state)) {
            bible_finish_with_toast(state, saved_scroll, "OOM");
            return;
        }
    }

    if(state->collection_count > 0 && state->collection == NULL) {
        bible_finish_with_toast(state, saved_scroll, "OOM");
        return;
    }

    /* 4. Build canonical ref for duplicate check */
    char new_ref[32];
    build_canonical_ref(&state->passage, new_ref, sizeof(new_ref));

    /* 5. Check for duplicate scripture_ref */
    for(uint8_t i = 0; i < state->collection_count; i++) {
        if(strcmp(state->collection[i].scripture_ref, new_ref) == 0) {
            /* Duplicate found — reload lines and show toast */
            bible_finish_with_toast(state, saved_scroll, "Már megvan");
            return;
        }
    }

    /* 6. Check capacity */
    if(state->collection_count >= BIBLE_MAX_COLLECTION) {
        bible_finish_with_toast(state, saved_scroll, "Megtelt");
        return;
    }

    /* 7. Build display ref */
    char display_ref[32];
    build_display_ref(&state->passage, display_ref, sizeof(display_ref));

    /* 8. Ensure collection capacity and append new entry */
    if(!bible_collection_ensure(state, state->collection_count + 1) || !state->collection) {
        bible_finish_with_toast(state, saved_scroll, "OOM");
        return;
    }
    BibleCollectionEntry* e = &state->collection[state->collection_count];
    memset(e, 0, sizeof(BibleCollectionEntry));
    strlcpy(e->scripture_ref, new_ref, sizeof(e->scripture_ref));
    strlcpy(e->scripture_display_ref, display_ref, sizeof(e->scripture_display_ref));
    strlcpy(e->scripture_translation, "KAR", sizeof(e->scripture_translation));
    e->book_index = state->passage.book_index;
    e->chapter = state->passage.chapter;
    e->start_verse = state->passage.start_verse;
    e->end_verse = state->passage.end_verse;
    bible_stamp_now(e->captured_at, sizeof(e->captured_at));
    e->note[0] = '\0';

    state->collection_count++;

    /* 9. Write collection to SD */
    bool saved = bible_storage_save_collection(state);
    if(!saved) {
        /* Rollback: remove the entry we just added */
        state->collection_count--;
    }

    /* 10. Reload lines (restore reader display) and toast.
     * An OOM toast from the reload wins over Saved / Save failed. */
    bible_finish_with_toast(state, saved_scroll, saved ? "Mentve!" : "Mentés hiba");
}

/* ============================================================================
 * load_collection_for_read — load a saved passage back into the reader
 * ============================================================================ */

bool bible_storage_load_verses_for_entry(BibleAppState* state, uint8_t entry_index) {
    furi_check(state);
    if(entry_index >= state->collection_count) return false;
    if(state->collection == NULL) {
        bible_toast_set(&state->toast, "OOM");
        return false;
    }

    const BibleCollectionEntry* e = &state->collection[entry_index];

    /* 1. Save scroll and clear lines (defrag) */
    uint16_t saved_scroll = state->scroll_offset;
    state->line_count = 0;

    /* 2. Load the full chapter from SD and jump to the saved start_verse */
    bool loaded = bible_load_chapter(e->book_index, e->chapter, 0, 0, state);

    if(!loaded) {
        /* Restore previous display state if possible */
        state->scroll_offset = saved_scroll;
        return false;
    }

    /* 3. Set navigation state and position scroll at e->start_verse */
    state->selected_book = e->book_index;
    if(e->book_index < BIBLE_BOOK_COUNT && OSIS_BOOK_NAMES[e->book_index]) {
        strlcpy(
            state->selected_book_name,
            OSIS_BOOK_NAMES[e->book_index],
            sizeof(state->selected_book_name));
    }
    state->selected_chapter = e->chapter;
    state->selected_start_verse = (e->start_verse > 0) ? e->start_verse : 1;
    state->selected_end_verse = (e->end_verse >= state->selected_start_verse) ?
                                    e->end_verse :
                                    state->selected_start_verse;
    state->scroll_offset = 0;
    if(e->start_verse > 1 && state->lines) {
        for(uint16_t i = 0; i < state->line_count; i++) {
            if(state->lines[i].verse_number >= e->start_verse &&
               state->lines[i].is_verse_number) {
                state->scroll_offset = i;
                break;
            }
        }
    }
    state->reader_on_chapter_page = false;
    state->reader_came_from_collection = true;

    return true;
}

/* ============================================================================
 * build_kindled_json — build NFC export JSON into caller-provided buffer
 * ============================================================================ */

static bool json_buf_append(char* buf, size_t buf_len, size_t* pos, const char* s);
static bool json_buf_append_escaped(char* buf, size_t buf_len, size_t* pos, const char* s);

typedef struct {
    char* buf;
    size_t len;
    size_t* pos;
    bool first_verse;
} EmitCtx;

static bool emit_verse_cb(uint16_t verse_num, const char* text, void* ctx) {
    EmitCtx* ectx = (EmitCtx*)ctx;
    char tmp[64];

    if(!ectx->first_verse) {
        if(!json_buf_append(ectx->buf, ectx->len, ectx->pos, ",")) return false;
    }
    ectx->first_verse = false;

    snprintf(tmp, sizeof(tmp), "{\"number\":%u,\"text\":\"", (unsigned int)verse_num);
    if(!json_buf_append(ectx->buf, ectx->len, ectx->pos, tmp)) return false;
    if(!json_buf_append_escaped(ectx->buf, ectx->len, ectx->pos, text)) return false;
    if(!json_buf_append(ectx->buf, ectx->len, ectx->pos, "\"}")) return false;
    return true;
}

static bool json_buf_append(char* buf, size_t buf_len, size_t* pos, const char* s) {
    size_t s_len = strlen(s);
    if(*pos + s_len >= buf_len) return false;
    memcpy(buf + *pos, s, s_len);
    *pos += s_len;
    buf[*pos] = '\0';
    return true;
}

static bool json_buf_append_escaped(char* buf, size_t buf_len, size_t* pos, const char* s) {
    const char* p = s;
    while(*p != '\0') {
        char c = *p;
        const char* esc = NULL;
        if(c == '"') {
            esc = "\\\"";
        } else if(c == '\\') {
            esc = "\\\\";
        } else if(c == '\n') {
            esc = "\\n";
        } else if(c == '\r') {
            esc = "\\r";
        } else if(c == '\t') {
            esc = "\\t";
        }
        if(esc != NULL) {
            size_t esc_len = strlen(esc);
            if(*pos + esc_len >= buf_len) return false;
            memcpy(buf + *pos, esc, esc_len);
            *pos += esc_len;
        } else {
            if(*pos + 1 >= buf_len) return false;
            buf[(*pos)++] = c;
        }
        p++;
    }
    buf[*pos] = '\0';
    return true;
}

bool bible_storage_build_kindled_json(BibleAppState* state, char* out_buf, size_t out_len) {
    furi_check(state);
    furi_check(out_buf);
    furi_check(out_len > 0);

    if(state->collection_count == 0 || state->collection == NULL) {
        out_buf[0] = '\0';
        if(state->collection_count > 0 && state->collection == NULL) {
            bible_toast_set(&state->toast, "OOM");
        }
        return false;
    }

    size_t pos = 0;
    out_buf[0] = '\0';

    char exported_at[32];
    bible_stamp_now(exported_at, sizeof(exported_at));
    char export_header[160];
    if(exported_at[0] != '\0') {
        snprintf(
            export_header,
            sizeof(export_header),
            "{\"format\":\"kindled\",\"version\":1,\"exported_at\":\"%s\","
            "\"schema_version\":1,\"counts\":{\"blocks\":",
            exported_at);
    } else {
        snprintf(
            export_header,
            sizeof(export_header),
            "{\"format\":\"kindled\",\"version\":1,"
            "\"schema_version\":1,\"counts\":{\"blocks\":");
    }
    if(!json_buf_append(out_buf, out_len, &pos, export_header)) return false;

    char num_buf[8];
    snprintf(num_buf, sizeof(num_buf), "%u", (unsigned int)state->collection_count);
    if(!json_buf_append(out_buf, out_len, &pos, num_buf)) return false;

    if(!json_buf_append(
           out_buf,
           out_len,
           &pos,
           ",\"entities\":0,\"links\":0,\"reflections\":0,\"life_stages\":0},"
           "\"data\":{\"blocks\":["))
        return false;

    /* Save original passage metadata so we can restore it after using the scanner.
     * Lines are not touched by this function (caller is on Collection screen). */
    BiblePassage saved_passage = state->passage;

    for(uint8_t i = 0; i < state->collection_count; i++) {
        if(i > 0) {
            if(!json_buf_append(out_buf, out_len, &pos, ",")) {
                goto build_fail;
            }
        }

        const BibleCollectionEntry* e = &state->collection[i];

        char block_buf[256];
        snprintf(
            block_buf,
            sizeof(block_buf),
            "{\"id\":\"block-%u\",\"type\":\"scripture\",\"content\":\"",
            (unsigned int)i);
        if(!json_buf_append(out_buf, out_len, &pos, block_buf)) {
            goto build_fail;
        }
        if(!json_buf_append_escaped(out_buf, out_len, &pos, e->scripture_display_ref)) {
            goto build_fail;
        }

        snprintf(
            block_buf,
            sizeof(block_buf),
            "\",\"scripture_ref\":\"%s\",\"scripture_display_ref\":\"",
            e->scripture_ref);
        if(!json_buf_append(out_buf, out_len, &pos, block_buf)) {
            goto build_fail;
        }
        if(!json_buf_append_escaped(out_buf, out_len, &pos, e->scripture_display_ref)) {
            goto build_fail;
        }

        snprintf(
            block_buf,
            sizeof(block_buf),
            "\",\"scripture_translation\":\"%s\",\"scripture_verses\":[",
            e->scripture_translation);
        if(!json_buf_append(out_buf, out_len, &pos, block_buf)) {
            goto build_fail;
        }

        /* Stream verses from SD via callback — no RAM verse array */
        typedef struct {
            char* buf;
            size_t len;
            size_t* pos;
            bool first_verse;
        } EmitCtx;

        BibleVerseCallback emit_verse = &emit_verse_cb;
        EmitCtx cb_ctx = {out_buf, out_len, &pos, true};
        bool scanned = bible_load_chapter_verse_scan(
            e->book_index, e->chapter, e->start_verse, e->end_verse, emit_verse, &cb_ctx);

        if(!scanned) {
            /* No verses scanned — write empty array (already opened [) */
        }

        if(!json_buf_append(out_buf, out_len, &pos, "],\"source\":\"manual\",\"captured_at\":\"")) {
            goto build_fail;
        }
        if(!json_buf_append_escaped(out_buf, out_len, &pos, e->captured_at)) {
            goto build_fail;
        }
        if(!json_buf_append(out_buf, out_len, &pos, "\",\"modified_at\":\"")) {
            goto build_fail;
        }
        if(!json_buf_append_escaped(out_buf, out_len, &pos, e->captured_at)) {
            goto build_fail;
        }
        if(!json_buf_append(out_buf, out_len, &pos, "\",\"tags\":[]}")) {
            goto build_fail;
        }
    }

    if(!json_buf_append(
           out_buf,
           out_len,
           &pos,
           "],\"entities\":[],\"links\":[],\"reflections\":[],\"life_stages\":[]}}")) {
        goto build_fail;
    }

    /* Restore original passage metadata */
    state->passage = saved_passage;
    return true;

build_fail:
    /* Restore original passage metadata on failure too */
    state->passage = saved_passage;
    return false;
}

bool bible_storage_save_last_read(const BibleAppState* state) {
    if(!state || state->passage.verse_count == 0 || state->passage.book_index >= BIBLE_BOOK_COUNT) {
        return false;
    }

    Storage* storage = furi_record_open(RECORD_STORAGE);
    if(!storage) return false;

    File* file = storage_file_alloc(storage);
    if(!file) {
        furi_record_close(RECORD_STORAGE);
        return false;
    }

    if(!storage_file_open(file, LAST_READ_PATH, FSAM_WRITE, FSOM_OPEN_ALWAYS)) {
        bible_close_storage_file(file);
        return false;
    }

    storage_file_truncate(file);

    uint8_t buf[6];
    buf[0] = LAST_READ_MAGIC;
    buf[1] = state->passage.book_index;
    buf[2] = (uint8_t)(state->passage.chapter & 0xFF);
    buf[3] = (uint8_t)((state->passage.chapter >> 8) & 0xFF);
    buf[4] = (uint8_t)(state->scroll_offset & 0xFF);
    buf[5] = (uint8_t)((state->scroll_offset >> 8) & 0xFF);

    size_t written = storage_file_write(file, buf, sizeof(buf));
    bible_close_storage_file(file);
    return written == sizeof(buf);
}

bool bible_storage_load_last_read(BibleAppState* state) {
    if(!state) return false;

    Storage* storage = furi_record_open(RECORD_STORAGE);
    if(!storage) return false;

    File* file = storage_file_alloc(storage);
    if(!file) {
        furi_record_close(RECORD_STORAGE);
        return false;
    }

    if(!storage_file_open(file, LAST_READ_PATH, FSAM_READ, FSOM_OPEN_EXISTING)) {
        bible_close_storage_file(file);
        return false;
    }

    uint8_t buf[6];
    size_t n = storage_file_read(file, buf, sizeof(buf));
    bible_close_storage_file(file);

    if(n != sizeof(buf) || buf[0] != LAST_READ_MAGIC) {
        return false;
    }

    uint8_t book = buf[1];
    uint16_t chapter = (uint16_t)buf[2] | ((uint16_t)buf[3] << 8);
    uint16_t scroll = (uint16_t)buf[4] | ((uint16_t)buf[5] << 8);

    if(book >= BIBLE_BOOK_COUNT || chapter == 0 || chapter > BOOK_CHAPTER_COUNTS[book]) {
        return false;
    }

    if(!bible_load_chapter(book, chapter, 0, 0, state) || state->line_count == 0) {
        return false;
    }

    state->selected_book = book;
    if(OSIS_BOOK_NAMES[book]) {
        strlcpy(state->selected_book_name, OSIS_BOOK_NAMES[book], sizeof(state->selected_book_name));
    }
    state->selected_chapter = chapter;
    state->selected_genre = get_genre_for_book(book);
    state->selected_testament = BIBLE_GENRES[state->selected_genre].testament;
    state->book_scroll = (book >= 5) ? (book - 4) : 0;
    state->scroll_offset = (scroll < state->line_count) ? scroll : 0;
    state->reader_on_chapter_page = false;
    state->reader_came_from_collection = false;
    return true;
}
