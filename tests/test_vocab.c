#include "test_runner.h"
#include "vocab.h"

static void test_ids_follow_insertion_order(void) {
    Vocab v;
    CHECK_INT(vocab_init(&v), 0);
    CHECK_INT(vocab_add(&v, "a"), 0);
    CHECK_INT(vocab_add(&v, "b"), 1);
    CHECK_STR(vocab_str(&v, 1), "b");
    CHECK_INT(vocab_lookup(&v, "a"), 0);
    vocab_free(&v);
}

static void test_a_string_can_only_be_added_once(void) {
    Vocab v;
    vocab_init(&v);
    CHECK_INT(vocab_add(&v, "a"), 0);
    CHECK_INT(vocab_add(&v, "a"), -1);
    CHECK_INT(v.size, 1);
    vocab_free(&v);
}

static void test_unknown_strings_and_ids_are_not_found(void) {
    Vocab v;
    vocab_init(&v);
    vocab_add(&v, "a");
    CHECK_INT(vocab_lookup(&v, "missing"), -1);
    CHECK(vocab_str(&v, 1) == NULL);
    CHECK(vocab_str(&v, -1) == NULL);
    vocab_free(&v);
}

static void test_lookups_work_after_the_table_grows(void) {
    Vocab v;
    vocab_init(&v);
    char buf[16];
    for (int i = 0; i < 5000; i++) {
        snprintf(buf, sizeof(buf), "t%d", i);
        CHECK_INT(vocab_add(&v, buf), i);
    }
    CHECK_INT(vocab_lookup(&v, "t0"), 0);
    CHECK_INT(vocab_lookup(&v, "t4999"), 4999);
    vocab_free(&v);
}

static void test_byte_tokens_take_the_first_256_ids(void) {
    Vocab v;
    vocab_init(&v);
    CHECK_INT(vocab_add_bytes(&v), 0);
    CHECK_INT(v.size, 256);
    CHECK_STR(vocab_str(&v, 0x41), "<41>");
    CHECK_INT(vocab_lookup(&v, "<ff>"), 255);
    vocab_free(&v);
}

int main(void) {
    printf("vocab\n");
    RUN(test_ids_follow_insertion_order);
    RUN(test_a_string_can_only_be_added_once);
    RUN(test_unknown_strings_and_ids_are_not_found);
    RUN(test_lookups_work_after_the_table_grows);
    RUN(test_byte_tokens_take_the_first_256_ids);
    DONE();
}
