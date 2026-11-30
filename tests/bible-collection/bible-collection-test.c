/* Host checks for collection save/load bounds. */
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "bible_json_writer.h"
#include "bible_state.h"
#include "bible_collection.h"

static size_t fail_sink(void* ctx, const uint8_t* data, size_t len) {
    (void)ctx;
    (void)data;
    (void)len;
    return 0;
}

static void test_writer_stops_after_failed_flush(void) {
    struct {
        BibleJsonWriter writer;
        uint32_t canary;
    } wrapped;
    memset(&wrapped, 0, sizeof(wrapped));
    wrapped.canary = 0xA5A5A5A5u;
    bible_json_writer_init(&wrapped.writer, fail_sink, NULL);

    for(int i = 0; i < 4000; i++) {
        bible_json_writer_push_byte(&wrapped.writer, (uint8_t)'A');
    }

    assert(wrapped.writer.failed);
    assert(wrapped.writer.pos <= sizeof(wrapped.writer.buf));
    assert(wrapped.canary == 0xA5A5A5A5u);
    assert(!bible_json_writer_finish(&wrapped.writer));
}

typedef struct {
    const uint8_t* data;
    size_t len;
    size_t pos;
    size_t chunk;
} MemSource;

static size_t mem_read(void* ctx, uint8_t* dst, size_t max_n) {
    MemSource* src = ctx;
    size_t left = src->len - src->pos;
    size_t n = left < max_n ? left : max_n;
    if(n > src->chunk) n = src->chunk;
    if(n == 0) return 0;
    memcpy(dst, src->data + src->pos, n);
    src->pos += n;
    return n;
}

static void test_loads_past_old_2kb_cap(void) {
    char json[8192];
    size_t used = 0;
    used += (size_t)snprintf(
        json + used, sizeof(json) - used, "{\"version\":\"kindled-flipper-v2\",\"passages\":[");
    const int count = 16;
    for(int i = 0; i < count; i++) {
        used += (size_t)snprintf(
            json + used,
            sizeof(json) - used,
            "%s{\"scripture_ref\":\"JHN.3.%d\",\"scripture_display_ref\":\"János 3:%d\","
            "\"scripture_translation\":\"KAR\",\"book_index\":42,\"chapter\":3,"
            "\"start_verse\":%d,\"end_verse\":%d,\"captured_at\":\"2026-11-30T15:00:00Z\","
            "\"note\":\"\"}",
            i ? "," : "",
            i + 1,
            i + 1,
            i + 1,
            i + 1);
    }
    used += (size_t)snprintf(json + used, sizeof(json) - used, "]}");
    assert(used > 2048);
    assert(used < sizeof(json));

    MemSource src = {
        .data = (const uint8_t*)json,
        .len = used,
        .pos = 0,
        .chunk = 64,
    };
    BibleAppState state;
    bible_app_state_init(&state);
    assert(bible_collection_load_from(&state, mem_read, &src));
    assert(state.collection_loaded);
    assert(state.collection_count == count);
    assert(strcmp(state.collection[0].scripture_ref, "JHN.3.1") == 0);
    assert(strcmp(state.collection[count - 1].scripture_ref, "JHN.3.16") == 0);
    assert(strcmp(state.collection[count - 1].scripture_display_ref, "János 3:16") == 0);
    free(state.collection);
}

static void test_truncated_entry_is_not_loaded(void) {
    const char* json = "{\"passages\":[{\"scripture_ref\":\"JHN.3.16\",\"note\":\"cut";
    MemSource src = {
        .data = (const uint8_t*)json,
        .len = strlen(json),
        .pos = 0,
        .chunk = 16,
    };
    BibleAppState state;
    bible_app_state_init(&state);
    assert(!bible_collection_load_from(&state, mem_read, &src));
    assert(!state.collection_loaded);
    assert(state.collection_count == 0);
    free(state.collection);
}

int main(void) {
    test_writer_stops_after_failed_flush();
    test_loads_past_old_2kb_cap();
    test_truncated_entry_is_not_loaded();
    printf("bible_collection_test: ok\n");
    return 0;
}
