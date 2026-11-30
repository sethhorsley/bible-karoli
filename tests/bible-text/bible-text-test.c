/* Host checks for the UTF-8 <-> Latin-2 helpers used by the reader. */
#include <assert.h>
#include <stdio.h>
#include <string.h>

#include "bible_text.h"

static void test_roundtrip_john(void) {
    const char* verse = "Mert úgy szerette, hogy az ő Fiát adta";
    char latin[64];
    char back[64];
    bible_utf8_to_latin2(verse, latin, sizeof(latin));
    /* ú and á and ő are one Latin-2 byte each, so the folded form is shorter. */
    assert(strlen(latin) < strlen(verse));
    assert(strchr(latin, (char)0xF5) != NULL); /* ő */
    bible_latin2_to_utf8(latin, back, sizeof(back));
    assert(strcmp(back, verse) == 0);
}

static void test_double_acute_bytes(void) {
    char latin[8];
    bible_utf8_to_latin2("őűŐŰ", latin, sizeof(latin));
    assert((unsigned char)latin[0] == 0xF5);
    assert((unsigned char)latin[1] == 0xFB);
    assert((unsigned char)latin[2] == 0xD5);
    assert((unsigned char)latin[3] == 0xDB);
    assert(latin[4] == '\0');
    char back[16];
    bible_latin2_to_utf8(latin, back, sizeof(back));
    assert(strcmp(back, "őűŐŰ") == 0);
}

static void test_misencoded_capital_u(void) {
    char latin[8];
    /* U+00DB is the Latin-1 misreading of Latin-2 Ű. Fold it to the same byte. */
    bible_utf8_to_latin2("\u00dbzöm", latin, sizeof(latin));
    assert((unsigned char)latin[0] == 0xDB);
    char back[16];
    bible_latin2_to_utf8(latin, back, sizeof(back));
    assert(strcmp(back, "Űzöm") == 0);
}

static void test_filter_key_folds_accents(void) {
    assert(bible_filter_key("Ámos") == 'A');
    assert(bible_filter_key("Ézsaiás") == 'E');
    assert(bible_filter_key("1 Mózes") == '1');
    assert(bible_filter_key("4 Mózes") == '4');
    assert(bible_filter_key("Őrizet") == 'O');
    assert(bible_filter_key("Zsoltárok") == 'Z');
}

int main(void) {
    test_roundtrip_john();
    test_double_acute_bytes();
    test_misencoded_capital_u();
    test_filter_key_folds_accents();
    printf("bible_text_test: ok\n");
    return 0;
}
