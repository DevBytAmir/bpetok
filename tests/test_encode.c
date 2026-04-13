#include "test_runner.h"
#include "encode.h"
#include "error.h"
#include "train.h"

static Vocab     vocab;
static MergeList merges;
static char      err[ERR_LEN];

static void setup(void) {
    char *path = temp_file("hello world hello world hello there\n");
    vocab_init(&vocab);
    merges_init(&merges);
    if (train_bpe(&vocab, &merges, path, 280, err) < 0) printf("setup: %s\n", err);
    remove_file(path);
}

static int round_trips(const char *text) {
    size_t n;
    int   *ids = encode_text(&vocab, &merges, text, &n, err);
    char  *back = ids ? decode_tokens(&vocab, ids, n, err) : NULL;
    int    same = back && strcmp(back, text) == 0;
    free(ids);
    free(back);
    return same;
}

static void test_text_round_trips(void) {
    CHECK(round_trips("hello world"));
    CHECK(round_trips("  spaces\tand\nnew lines  "));
    CHECK(round_trips("Hyvää päivää 😀"));
}

static void test_every_byte_round_trips(void) {
    char text[256];
    for (int i = 1; i < 256; i++) text[i - 1] = (char)i;
    text[255] = '\0';
    CHECK(round_trips(text));
}

static void test_learned_words_become_one_token(void) {
    size_t n;
    int *ids = encode_text(&vocab, &merges, " world", &n, err);
    CHECK(ids != NULL);
    CHECK_INT(n, 1);
    free(ids);
}

static void test_empty_text_gives_no_tokens(void) {
    size_t n = 99;
    int *ids = encode_text(&vocab, &merges, "", &n, err);
    CHECK(ids != NULL);
    CHECK_INT(n, 0);
    free(ids);
}

static void test_unknown_ids_cannot_be_decoded(void) {
    int ids[] = { 0, 100000 };
    CHECK(decode_tokens(&vocab, ids, 2, err) == NULL);
    CHECK(strstr(err, "100000") != NULL);
}

static void test_plain_text_tokens_decode_as_written(void) {
    Vocab v;
    vocab_init(&v);
    vocab_add(&v, "<|endoftext|>");
    vocab_add(&v, "<4a>i");
    int ids[] = { 1, 0 };
    char *text = decode_tokens(&v, ids, 2, err);
    CHECK_STR(text, "Ji<|endoftext|>");
    free(text);
    vocab_free(&v);
}

int main(void) {
    printf("encode\n");
    setup();
    RUN(test_text_round_trips);
    RUN(test_every_byte_round_trips);
    RUN(test_learned_words_become_one_token);
    RUN(test_empty_text_gives_no_tokens);
    RUN(test_unknown_ids_cannot_be_decoded);
    RUN(test_plain_text_tokens_decode_as_written);
    vocab_free(&vocab);
    merges_free(&merges);
    DONE();
}
