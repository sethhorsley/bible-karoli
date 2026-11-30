#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

/* 512-byte streaming JSON writer. A failed sink stops further appends so the
 * buffer index cannot run past buf[]. */

typedef size_t (*BibleJsonSink)(void* ctx, const uint8_t* data, size_t len);

typedef struct {
    BibleJsonSink sink;
    void* ctx;
    uint8_t buf[512];
    uint16_t pos;
    uint32_t total_written;
    bool failed;
} BibleJsonWriter;

static inline void bible_json_writer_init(BibleJsonWriter* w, BibleJsonSink sink, void* ctx) {
    memset(w, 0, sizeof(*w));
    w->sink = sink;
    w->ctx = ctx;
}

static inline void bible_json_writer_flush(BibleJsonWriter* w) {
    if(w->pos == 0 || w->failed) return;
    size_t written = w->sink ? w->sink(w->ctx, w->buf, w->pos) : 0;
    if(written != w->pos) {
        w->failed = true;
    } else {
        w->total_written += (uint32_t)written;
    }
    w->pos = 0;
}

static inline void bible_json_writer_push_byte(BibleJsonWriter* w, uint8_t b) {
    if(w->failed) return;
    if(w->pos >= sizeof(w->buf)) {
        bible_json_writer_flush(w);
        if(w->failed) return;
    }
    w->buf[w->pos++] = b;
}

static inline void bible_json_writer_push_bytes(BibleJsonWriter* w, const uint8_t* bytes, size_t len) {
    for(size_t i = 0; i < len; i++) {
        bible_json_writer_push_byte(w, bytes[i]);
    }
}

static inline void bible_json_writer_push_str(BibleJsonWriter* w, const char* s) {
    bible_json_writer_push_bytes(w, (const uint8_t*)s, strlen(s));
}

static inline void bible_json_writer_push_u16(BibleJsonWriter* w, uint16_t n) {
    char tmp[6];
    uint8_t i = 0;
    if(n == 0) {
        tmp[i++] = '0';
    } else {
        while(n > 0) {
            tmp[i++] = (char)('0' + (n % 10));
            n /= 10;
        }
    }
    for(int j = (int)i - 1; j >= 0; j--) {
        bible_json_writer_push_byte(w, (uint8_t)tmp[j]);
    }
}

static inline void bible_json_writer_push_escaped(BibleJsonWriter* w, const char* s) {
    const char* p = s;
    while(*p != '\0') {
        char c = *p;
        if(c == '"') {
            bible_json_writer_push_str(w, "\\\"");
        } else if(c == '\\') {
            bible_json_writer_push_str(w, "\\\\");
        } else if(c == '\n') {
            bible_json_writer_push_str(w, "\\n");
        } else if(c == '\r') {
            bible_json_writer_push_str(w, "\\r");
        } else if(c == '\t') {
            bible_json_writer_push_str(w, "\\t");
        } else {
            bible_json_writer_push_byte(w, (uint8_t)c);
        }
        p++;
    }
}

static inline bool bible_json_writer_finish(BibleJsonWriter* w) {
    bible_json_writer_flush(w);
    return !w->failed && w->total_written > 0;
}
