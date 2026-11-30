#pragma once

#include <stddef.h>
#include <stdint.h>

#include "bible_state.h"

/* Read callback. Return 0 at end of input. */
typedef size_t (*BibleByteSource)(void* ctx, uint8_t* dst, size_t max_n);

/**
 * Parse a collection JSON stream into state->collection.
 *
 * Accepts every passage the writer can store (up to BIBLE_MAX_COLLECTION).
 * A truncated entry, or a file with more passages than that, leaves the
 * collection unloaded so a later save cannot overwrite the unread tail.
 */
bool bible_collection_load_from(BibleAppState* state, BibleByteSource read, void* ctx);
