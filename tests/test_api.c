#include "test_runner.h"
#include "bpetok.h"

static void test_train_encode_decode(void) {
    char *corpus = temp_file("the cat sat on the mat with the hat\n");
    BpeTok *tok = bpetok_create();
    CHECK(tok != NULL);
    CHECK_INT(bpetok_train(tok, corpus, 300), 0);
    CHECK(bpetok_vocab_size(tok) > 256);
    size_t n;
    int  *ids  = bpetok_encode(tok, "the hat sat", &n);
    char *text = bpetok_decode(tok, ids, n);
    CHECK_STR(text, "the hat sat");
    CHECK(n < strlen("the hat sat"));
    bpetok_free_tokens(ids);
    bpetok_free_string(text);
    bpetok_free(tok);
    remove_file(corpus);
}

static void test_errors_are_reported(void) {
    BpeTok *tok = bpetok_create();
    CHECK_INT(bpetok_train(tok, "/nonexistent/corpus.txt", 300), -1);
    CHECK(strstr(bpetok_error(tok), "cannot open") != NULL);
    CHECK_INT(bpetok_train(tok, "/nonexistent/corpus.txt", 10), -1);
    CHECK(strstr(bpetok_error(tok), "at least 256") != NULL);
    bpetok_free(tok);
}

static void test_an_empty_tokenizer_cannot_encode(void) {
    BpeTok *tok = bpetok_create();
    size_t n;
    CHECK(bpetok_encode(tok, "a", &n) == NULL);
    CHECK(strstr(bpetok_error(tok), "no token for byte") != NULL);
    bpetok_free(tok);
}

static void test_the_version_matches_the_header(void) {
    CHECK_STR(bpetok_version(), BPETOK_VERSION);
}

int main(void) {
    printf("api\n");
    RUN(test_train_encode_decode);
    RUN(test_errors_are_reported);
    RUN(test_an_empty_tokenizer_cannot_encode);
    RUN(test_the_version_matches_the_header);
    DONE();
}
