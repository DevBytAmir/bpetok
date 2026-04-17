#include "test_runner.h"
#include "encode.h"
#include "error.h"
#include "io.h"
#include "train.h"

static char err[ERR_LEN];

static void test_a_saved_vocabulary_loads_back_the_same(void) {
    char *corpus = temp_file("low lower lowest newer newest\n");
    char *saved  = temp_file(NULL);
    Vocab v, w;
    MergeList m, n;
    vocab_init(&v); merges_init(&m);
    vocab_init(&w); merges_init(&n);
    CHECK_INT(train_bpe(&v, &m, corpus, 270, err), 0);
    CHECK_INT(io_save(&v, &m, saved, err), 0);
    CHECK_INT(io_load(&w, &n, saved, err), 0);
    CHECK_INT(w.size, v.size);
    CHECK_INT(n.count, m.count);
    for (int i = 0; i < v.size; i++) CHECK_STR(vocab_str(&w, i), vocab_str(&v, i));
    for (int i = 0; i < m.count; i++) CHECK_INT(n.rules[i].result, m.rules[i].result);

    size_t a, b;
    int *x = encode_text(&v, &m, "the lowest newer", &a, err);
    int *y = encode_text(&w, &n, "the lowest newer", &b, err);
    CHECK_INT(a, b);
    CHECK(memcmp(x, y, a * sizeof(int)) == 0);
    free(x); free(y);
    vocab_free(&v); merges_free(&m);
    vocab_free(&w); merges_free(&n);
    remove_file(corpus);
    remove_file(saved);
}

static void test_windows_line_endings_load(void) {
    char *path = temp_file("bpetok 1\r\nvocab 2\r\n0 <61>\r\n1 <62>\r\nmerges 0\r\n");
    Vocab v;
    MergeList m;
    vocab_init(&v); merges_init(&m);
    CHECK_INT(io_load(&v, &m, path, err), 0);
    CHECK_STR(vocab_str(&v, 1), "<62>");
    vocab_free(&v); merges_free(&m);
    remove_file(path);
}

static void test_tokens_with_spaces_survive_a_round_trip(void) {
    char *path = temp_file(NULL);
    Vocab v, w;
    MergeList m, n;
    vocab_init(&v); merges_init(&m);
    vocab_init(&w); merges_init(&n);
    vocab_add(&v, " [SPECIAL TOKEN] ");
    CHECK_INT(io_save(&v, &m, path, err), 0);
    CHECK_INT(io_load(&w, &n, path, err), 0);
    CHECK_STR(vocab_str(&w, 0), " [SPECIAL TOKEN] ");
    vocab_free(&v); merges_free(&m);
    vocab_free(&w); merges_free(&n);
    remove_file(path);
}

static void test_other_files_are_rejected(void) {
    char *path = temp_file("{\"not\": \"a vocabulary\"}\n");
    Vocab v;
    MergeList m;
    vocab_init(&v); merges_init(&m);
    CHECK_INT(io_load(&v, &m, path, err), -1);
    CHECK(strstr(err, "not a bpetok vocabulary") != NULL);
    vocab_free(&v); merges_free(&m);
    remove_file(path);
}

static void test_a_merge_with_an_unknown_id_is_rejected(void) {
    char *path = temp_file("bpetok 1\nvocab 1\n0 <61>\nmerges 1\n0 0 7\n");
    Vocab v;
    MergeList m;
    vocab_init(&v); merges_init(&m);
    CHECK_INT(io_load(&v, &m, path, err), -1);
    CHECK(strstr(err, "line 5") != NULL);
    vocab_free(&v); merges_free(&m);
    remove_file(path);
}

int main(void) {
    printf("io\n");
    RUN(test_a_saved_vocabulary_loads_back_the_same);
    RUN(test_windows_line_endings_load);
    RUN(test_tokens_with_spaces_survive_a_round_trip);
    RUN(test_other_files_are_rejected);
    RUN(test_a_merge_with_an_unknown_id_is_rejected);
    DONE();
}
