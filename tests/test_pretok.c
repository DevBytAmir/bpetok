#include "test_runner.h"
#include "pretok.h"

/* Splits text and joins the pieces with '|'. */
static char *split(const char *text) {
    static char out[1024];
    size_t len = strlen(text), o = 0;
    for (size_t pos = 0; pos < len;) {
        size_t n = pretok_piece(text + pos, len - pos);
        if (pos) out[o++] = '|';
        memcpy(out + o, text + pos, n);
        o += n;
        pos += n;
    }
    out[o] = '\0';
    return out;
}

static void test_words_keep_one_leading_space(void) {
    CHECK_STR(split("Hello world"), "Hello| world");
}

static void test_letters_digits_and_symbols_split(void) {
    CHECK_STR(split("abc123!?"), "abc|123|!?");
    CHECK_STR(split("in 2026, ok."), "in| 2026|,| ok|.");
}

static void test_contractions_are_their_own_pieces(void) {
    CHECK_STR(split("it's we'll they've"), "it|'s| we|'ll| they|'ve");
}

static void test_extra_spaces_stay_before_the_word(void) {
    CHECK_STR(split("a   b"), "a|  | b");
    CHECK_STR(split("a\n\nb"), "a|\n|\n|b");
    CHECK_STR(split("end  "), "end|  ");
}

static void test_non_ascii_counts_as_letters(void) {
    CHECK_STR(split("Hyvää päivää"), "Hyvää| päivää");
}

int main(void) {
    printf("pretok\n");
    RUN(test_words_keep_one_leading_space);
    RUN(test_letters_digits_and_symbols_split);
    RUN(test_contractions_are_their_own_pieces);
    RUN(test_extra_spaces_stay_before_the_word);
    RUN(test_non_ascii_counts_as_letters);
    DONE();
}
