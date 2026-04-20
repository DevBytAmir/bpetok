#include "test_runner.h"
#include "bpetok.h"

/*
 * Compares encoding with GPT-2's own tokenizer. Needs GPT-2's vocab.json and
 * merges.txt in the directory named by BPETOK_GPT2_DIR, and is skipped without
 * it. The expected ids come from OpenAI's tiktoken ("gpt2" encoding).
 */
static BpeTok *tok;

static void expect(const char *text, const int *want, size_t want_len) {
    size_t n;
    int *ids = bpetok_encode(tok, text, &n);
    int same = ids && n == want_len && memcmp(ids, want, n * sizeof(int)) == 0;
    char *back = ids ? bpetok_decode(tok, ids, n) : NULL;
    int round_trip = back && strcmp(back, text) == 0;
    bpetok_free_tokens(ids);
    bpetok_free_string(back);
    CHECK(same);
    CHECK(round_trip);
}

#define EXPECT(text, ...) do {                                    \
    static const int want[] = { __VA_ARGS__ };                    \
    expect(text, want, sizeof(want) / sizeof(want[0]));           \
} while (0)

static void test_english_matches_gpt2(void) {
    EXPECT("Hello world, it's 2026!", 15496, 995, 11, 340, 338, 1160, 2075, 0);
    EXPECT("don't stop 'em, we'll see", 9099, 470, 2245, 705, 368, 11, 356, 1183, 766);
}

static void test_whitespace_matches_gpt2(void) {
    EXPECT("The year 1999 was  great.\n\nNew paragraph:\tdone",
           464, 614, 7358, 373, 220, 1049, 13, 198, 198, 3791, 7322, 25, 197, 28060);
}

static void test_non_ascii_matches_gpt2(void) {
    EXPECT("Hyvää päivää, mitä kuuluu? 東京 😀",
           21217, 85, 11033, 11033, 279, 11033, 452, 11033, 11033, 11, 10255, 11033,
           479, 84, 377, 12303, 30, 10545, 251, 109, 12859, 105, 30325, 222);
}

int main(void) {
    printf("gpt2\n");
    const char *dir = getenv("BPETOK_GPT2_DIR");
    if (!dir || !*dir) {
        printf("  skipped: set BPETOK_GPT2_DIR to a folder with vocab.json and merges.txt\n\n");
        return 0;
    }
    char vocab[4096], merges[4096];
    snprintf(vocab, sizeof(vocab), "%s/vocab.json", dir);
    snprintf(merges, sizeof(merges), "%s/merges.txt", dir);
    tok = bpetok_create();
    if (bpetok_import_gpt2(tok, vocab, merges) < 0) {
        printf("  cannot import: %s\n", bpetok_error(tok));
        bpetok_free(tok);
        return 1;
    }
    RUN(test_english_matches_gpt2);
    RUN(test_whitespace_matches_gpt2);
    RUN(test_non_ascii_matches_gpt2);
    bpetok_free(tok);
    DONE();
}
