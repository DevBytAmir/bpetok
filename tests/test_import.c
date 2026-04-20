#include "test_runner.h"
#include "encode.h"
#include "error.h"
#include "import.h"

/* "\xc4\xa0" is "Ġ", the character GPT-2 uses for a space. */
#define G "\xc4\xa0"

static const char *VOCAB_JSON =
    "{\"h\": 0, \"i\": 1, \"" G "\": 2, \"hi\": 3, \"" G "hi\": 4}";
static const char *MERGES_TXT = "#version: 0.2\nh i\n" G " hi\n";

static char err[ERR_LEN];

static void encode_hi(Vocab *v, MergeList *m, int *first, int *second, size_t *n) {
    int *ids = encode_text(v, m, "hi hi", n, err);
    *first  = ids && *n > 0 ? ids[0] : -1;
    *second = ids && *n > 1 ? ids[1] : -1;
    free(ids);
}

static void test_gpt2_files_import_and_encode(void) {
    char *vocab = temp_file(VOCAB_JSON), *merges = temp_file(MERGES_TXT);
    Vocab v;
    MergeList m;
    vocab_init(&v); merges_init(&m);
    CHECK_INT(import_gpt2(&v, &m, vocab, merges, err), 0);
    CHECK_INT(v.size, 5);
    CHECK_INT(m.count, 2);
    CHECK_STR(vocab_str(&v, 4), "<20><68><69>");

    int a, b;
    size_t n;
    encode_hi(&v, &m, &a, &b, &n);
    CHECK_INT(n, 2);
    CHECK_INT(a, 3);
    CHECK_INT(b, 4);
    vocab_free(&v); merges_free(&m);
    remove_file(vocab); remove_file(merges);
}

static void test_ids_with_gaps_are_rejected(void) {
    char *vocab = temp_file("{\"h\": 0, \"i\": 2}"), *merges = temp_file("");
    Vocab v;
    MergeList m;
    vocab_init(&v); merges_init(&m);
    CHECK_INT(import_gpt2(&v, &m, vocab, merges, err), -1);
    CHECK(strstr(err, "without gaps") != NULL);
    vocab_free(&v); merges_free(&m);
    remove_file(vocab); remove_file(merges);
}

static void test_a_merge_of_unknown_tokens_is_rejected(void) {
    char *vocab = temp_file(VOCAB_JSON), *merges = temp_file("h x\n");
    Vocab v;
    MergeList m;
    vocab_init(&v); merges_init(&m);
    CHECK_INT(import_gpt2(&v, &m, vocab, merges, err), -1);
    CHECK(strstr(err, "line 1") != NULL || strstr(err, "merge 1") != NULL);
    vocab_free(&v); merges_free(&m);
    remove_file(vocab); remove_file(merges);
}

static void test_hugging_face_json_imports_with_added_tokens(void) {
    char *path = temp_file(
        "{\"added_tokens\": [{\"id\": 5, \"content\": \"<|endoftext|>\", \"special\": true}],"
        " \"pre_tokenizer\": {\"type\": \"ByteLevel\", \"add_prefix_space\": false},"
        " \"model\": {\"type\": \"BPE\","
        "   \"vocab\": {\"h\": 0, \"i\": 1, \"" G "\": 2, \"hi\": 3, \"" G "hi\": 4},"
        "   \"merges\": [\"h i\", [\"" G "\", \"hi\"]]}}");
    Vocab v;
    MergeList m;
    vocab_init(&v); merges_init(&m);
    CHECK_INT(import_hf(&v, &m, path, err), 0);
    CHECK_INT(v.size, 6);
    CHECK_INT(m.count, 2);
    CHECK_STR(vocab_str(&v, 5), "<|endoftext|>");

    int a, b;
    size_t n;
    encode_hi(&v, &m, &a, &b, &n);
    CHECK_INT(a, 3);
    CHECK_INT(b, 4);
    vocab_free(&v); merges_free(&m);
    remove_file(path);
}

static void test_tokenizers_that_are_not_byte_level_are_rejected(void) {
    char *path = temp_file(
        "{\"pre_tokenizer\": {\"type\": \"Whitespace\"},"
        " \"model\": {\"type\": \"BPE\", \"vocab\": {\"a\": 0}, \"merges\": []}}");
    Vocab v;
    MergeList m;
    vocab_init(&v); merges_init(&m);
    CHECK_INT(import_hf(&v, &m, path, err), -1);
    CHECK(strstr(err, "byte-level") != NULL);
    vocab_free(&v); merges_free(&m);
    remove_file(path);
}

int main(void) {
    printf("import\n");
    RUN(test_gpt2_files_import_and_encode);
    RUN(test_ids_with_gaps_are_rejected);
    RUN(test_a_merge_of_unknown_tokens_is_rejected);
    RUN(test_hugging_face_json_imports_with_added_tokens);
    RUN(test_tokenizers_that_are_not_byte_level_are_rejected);
    DONE();
}
