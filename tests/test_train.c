#include "test_runner.h"
#include "error.h"
#include "train.h"

static void train(const char *corpus, int vocab_size, Vocab *v, MergeList *m, int expect_rc) {
    char *path = temp_file(corpus);
    char  err[ERR_LEN] = "";
    vocab_init(v);
    merges_init(m);
    int rc = train_bpe(v, m, path, vocab_size, err);
    remove_file(path);
    if (rc != expect_rc) printf("(%s) ", err);
}

static void test_the_most_frequent_pair_is_merged_first(void) {
    Vocab v;
    MergeList m;
    train("aaabdaaabac", 257, &v, &m, 0);
    CHECK_INT(v.size, 257);
    CHECK_STR(vocab_str(&v, 256), "<61><61>");
    CHECK_INT(m.rules[0].left, 'a');
    CHECK_INT(m.rules[0].right, 'a');
    CHECK_INT(m.rules[0].result, 256);
    vocab_free(&v);
    merges_free(&m);
}

static void test_training_stops_at_the_vocab_size(void) {
    Vocab v;
    MergeList m;
    train("the quick brown fox jumps over the lazy dog\n", 270, &v, &m, 0);
    CHECK_INT(v.size, 270);
    CHECK_INT(m.count, 14);
    vocab_free(&v);
    merges_free(&m);
}

static void test_training_stops_when_no_pairs_are_left(void) {
    Vocab v;
    MergeList m;
    train("ab", 1000, &v, &m, 0);
    CHECK_INT(v.size, 257);
    CHECK_INT(m.count, 1);
    vocab_free(&v);
    merges_free(&m);
}

static void test_merges_never_cross_a_piece_boundary(void) {
    Vocab v;
    MergeList m;
    train("ab,ab,ab,ab", 300, &v, &m, 0);
    CHECK(vocab_lookup(&v, "<61><62>") >= 256);
    CHECK_INT(vocab_lookup(&v, "<62><2c>"), -1);
    vocab_free(&v);
    merges_free(&m);
}

static void test_a_missing_file_is_an_error(void) {
    Vocab v;
    MergeList m;
    char err[ERR_LEN] = "";
    vocab_init(&v);
    merges_init(&m);
    CHECK_INT(train_bpe(&v, &m, "/nonexistent/corpus.txt", 300, err), -1);
    CHECK(strstr(err, "cannot open") != NULL);
    vocab_free(&v);
    merges_free(&m);
}

int main(void) {
    printf("train\n");
    RUN(test_the_most_frequent_pair_is_merged_first);
    RUN(test_training_stops_at_the_vocab_size);
    RUN(test_training_stops_when_no_pairs_are_left);
    RUN(test_merges_never_cross_a_piece_boundary);
    RUN(test_a_missing_file_is_an_error);
    DONE();
}
