#pragma once

#include <stddef.h>
#include <stdint.h>

/* Verse lines are stored as ISO-8859-2 (Latin-2): one byte, one glyph.
 * The chapter pack and the UI strings stay UTF-8. Latin-2 holds every
 * Hungarian letter, including ő and ű, which Latin-1 does not.
 * canvas_draw_str is UTF-8, so a line is expanded back to UTF-8 when drawn.
 */

static inline const char* bible_utf8_decode(const char* s, uint16_t* cp) {
    const unsigned char c0 = (unsigned char)s[0];
    if(c0 == 0) {
        *cp = 0;
        return s;
    }
    if(c0 < 0x80) {
        *cp = c0;
        return s + 1;
    }
    if((c0 & 0xE0) == 0xC0 && (unsigned char)s[1] >= 0x80) {
        *cp = (uint16_t)(((c0 & 0x1F) << 6) | ((unsigned char)s[1] & 0x3F));
        return s + 2;
    }
    if((c0 & 0xF0) == 0xE0 && (unsigned char)s[1] >= 0x80 && (unsigned char)s[2] >= 0x80) {
        *cp = (uint16_t)(((c0 & 0x0F) << 12) | (((unsigned char)s[1] & 0x3F) << 6) |
                         ((unsigned char)s[2] & 0x3F));
        return s + 3;
    }
    *cp = '?';
    return s + 1;
}

/* Map one Unicode scalar to Latin-2. Unknown scalars become '?'. */
static inline uint8_t bible_cp_to_latin2(uint16_t cp) {
    if(cp < 0x80) return (uint8_t)cp;
    switch(cp) {
    case 0x00C1: return 0xC1; /* Á */
    case 0x00C9: return 0xC9; /* É */
    case 0x00CD: return 0xCD; /* Í */
    case 0x00D3: return 0xD3; /* Ó */
    case 0x00D6: return 0xD6; /* Ö */
    case 0x0150: return 0xD5; /* Ő */
    case 0x00DA: return 0xDA; /* Ú */
    case 0x00DC: return 0xDC; /* Ü */
    case 0x0170: return 0xDB; /* Ű */
    case 0x00DB: return 0xDB; /* Û, the mis-decoded capital Ű in one source */
    case 0x00E1: return 0xE1; /* á */
    case 0x00E9: return 0xE9; /* é */
    case 0x00ED: return 0xED; /* í */
    case 0x00F3: return 0xF3; /* ó */
    case 0x00F6: return 0xF6; /* ö */
    case 0x0151: return 0xF5; /* ő */
    case 0x00FA: return 0xFA; /* ú */
    case 0x00FC: return 0xFC; /* ü */
    case 0x0171: return 0xFB; /* ű */
    default: return '?';
    }
}

static inline void bible_utf8_to_latin2(const char* src, char* dst, size_t dst_len) {
    size_t n = 0;
    if(dst_len == 0) return;
    while(*src && n + 1 < dst_len) {
        uint16_t cp = 0;
        src = bible_utf8_decode(src, &cp);
        if(cp == 0) break;
        dst[n++] = (char)bible_cp_to_latin2(cp);
    }
    dst[n] = '\0';
}

static inline uint16_t bible_latin2_cp(unsigned char c) {
    switch(c) {
    case 0xC1: return 0x00C1;
    case 0xC9: return 0x00C9;
    case 0xCD: return 0x00CD;
    case 0xD3: return 0x00D3;
    case 0xD6: return 0x00D6;
    case 0xD5: return 0x0150;
    case 0xDA: return 0x00DA;
    case 0xDC: return 0x00DC;
    case 0xDB: return 0x0170;
    case 0xE1: return 0x00E1;
    case 0xE9: return 0x00E9;
    case 0xED: return 0x00ED;
    case 0xF3: return 0x00F3;
    case 0xF6: return 0x00F6;
    case 0xF5: return 0x0151;
    case 0xFA: return 0x00FA;
    case 0xFC: return 0x00FC;
    case 0xFB: return 0x0171;
    default: return c < 0x80 ? c : '?';
    }
}

/* Returns bytes written, not counting the NUL. */
static inline size_t bible_latin2_to_utf8(const char* src, char* dst, size_t dst_len) {
    size_t n = 0;
    if(dst_len == 0) return 0;
    while(*src) {
        uint16_t cp = bible_latin2_cp((unsigned char)*src++);
        if(cp < 0x80) {
            if(n + 1 >= dst_len) break;
            dst[n++] = (char)cp;
        } else if(cp < 0x800) {
            if(n + 2 >= dst_len) break;
            dst[n++] = (char)(0xC0 | (cp >> 6));
            dst[n++] = (char)(0x80 | (cp & 0x3F));
        } else {
            if(n + 3 >= dst_len) break;
            dst[n++] = (char)(0xE0 | (cp >> 12));
            dst[n++] = (char)(0x80 | ((cp >> 6) & 0x3F));
            dst[n++] = (char)(0x80 | (cp & 0x3F));
        }
    }
    dst[n] = '\0';
    return n;
}

/* First-letter key for the book filter. Accents fold onto the base letter. */
static inline char bible_filter_key(const char* name) {
    uint16_t cp = 0;
    if(!name || name[0] == '\0') return 0;
    bible_utf8_decode(name, &cp);
    if(cp >= '0' && cp <= '9') return (char)cp;
    switch(cp) {
    case 'A':
    case 'a':
    case 0x00C1:
    case 0x00E1: return 'A';
    case 'E':
    case 'e':
    case 0x00C9:
    case 0x00E9: return 'E';
    case 'I':
    case 'i':
    case 0x00CD:
    case 0x00ED: return 'I';
    case 'O':
    case 'o':
    case 0x00D3:
    case 0x00F3:
    case 0x00D6:
    case 0x00F6:
    case 0x0150:
    case 0x0151: return 'O';
    case 'U':
    case 'u':
    case 0x00DA:
    case 0x00FA:
    case 0x00DC:
    case 0x00FC:
    case 0x0170:
    case 0x0171: return 'U';
    default: break;
    }
    if(cp >= 'a' && cp <= 'z') return (char)(cp - 32);
    if(cp >= 'A' && cp <= 'Z') return (char)cp;
    return 0;
}
