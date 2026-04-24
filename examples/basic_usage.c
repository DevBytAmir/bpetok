/* Trains a small vocabulary, saves it, loads it back and round-trips a sentence.
   Build with `make`, then run ./examples/basic_usage <text file>. */
#include "bpetok.h"
#include <stdio.h>
#include <string.h>

int main(int argc, char **argv) {
    if (argc < 2) {
        fprintf(stderr, "usage: %s <text file>\n", argv[0]);
        return 2;
    }

    BpeTok *tok = bpetok_create();
    if (!tok || bpetok_train(tok, argv[1], 1000) < 0 || bpetok_save(tok, "example.bpe") < 0) {
        fprintf(stderr, "%s\n", tok ? bpetok_error(tok) : "out of memory");
        bpetok_free(tok);
        return 1;
    }
    bpetok_free(tok);

    tok = bpetok_create();
    if (!tok || bpetok_load(tok, "example.bpe") < 0) {
        fprintf(stderr, "%s\n", tok ? bpetok_error(tok) : "out of memory");
        bpetok_free(tok);
        return 1;
    }

    const char *text = "Byte pair encoding joins the most frequent pairs.";
    size_t n;
    int *ids = bpetok_encode(tok, text, &n);
    char *back = ids ? bpetok_decode(tok, ids, n) : NULL;
    if (!back) {
        fprintf(stderr, "%s\n", bpetok_error(tok));
        bpetok_free_tokens(ids);
        bpetok_free(tok);
        return 1;
    }

    printf("%zu bytes became %zu tokens:", strlen(text), n);
    for (size_t i = 0; i < n; i++) printf(" %d", ids[i]);
    printf("\ndecoded: %s\n", back);

    bpetok_free_tokens(ids);
    bpetok_free_string(back);
    bpetok_free(tok);
    return 0;
}
