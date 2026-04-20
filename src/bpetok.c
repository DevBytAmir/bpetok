#include "bpetok.h"
#include "encode.h"
#include "error.h"
#include "import.h"
#include "io.h"
#include "merges.h"
#include "train.h"
#include "vocab.h"
#include <stdlib.h>

struct BpeTok {
    Vocab     vocab;
    MergeList merges;
    char      error[ERR_LEN];
};

BpeTok *bpetok_create(void) {
    BpeTok *tok = calloc(1, sizeof(BpeTok));
    if (!tok) return NULL;
    if (vocab_init(&tok->vocab) < 0 || merges_init(&tok->merges) < 0) {
        bpetok_free(tok);
        return NULL;
    }
    return tok;
}

void bpetok_free(BpeTok *tok) {
    if (!tok) return;
    vocab_free(&tok->vocab);
    merges_free(&tok->merges);
    free(tok);
}

const char *bpetok_error(const BpeTok *tok) { return tok->error; }

static int reset(BpeTok *tok) {
    vocab_free(&tok->vocab);
    merges_free(&tok->merges);
    if (vocab_init(&tok->vocab) < 0 || merges_init(&tok->merges) < 0) {
        set_error(tok->error, "out of memory");
        return -1;
    }
    return 0;
}

int bpetok_train(BpeTok *tok, const char *path, int vocab_size) {
    if (vocab_size < 256) {
        set_error(tok->error, "vocab_size must be at least 256, got %d", vocab_size);
        return -1;
    }
    if (reset(tok) < 0) return -1;
    if (train_bpe(&tok->vocab, &tok->merges, path, vocab_size, tok->error) < 0) {
        reset(tok);
        return -1;
    }
    return 0;
}

int *bpetok_encode(BpeTok *tok, const char *text, size_t *out_len) {
    return encode_text(&tok->vocab, &tok->merges, text, out_len, tok->error);
}

char *bpetok_decode(BpeTok *tok, const int *ids, size_t len) {
    return decode_tokens(&tok->vocab, ids, len, tok->error);
}

void bpetok_free_tokens(int *ids) { free(ids); }
void bpetok_free_string(char *str) { free(str); }

int bpetok_save(BpeTok *tok, const char *path) {
    return io_save(&tok->vocab, &tok->merges, path, tok->error);
}

int bpetok_load(BpeTok *tok, const char *path) {
    if (reset(tok) < 0) return -1;
    if (io_load(&tok->vocab, &tok->merges, path, tok->error) < 0) {
        reset(tok);
        return -1;
    }
    return 0;
}

int bpetok_import_gpt2(BpeTok *tok, const char *vocab_json, const char *merges_txt) {
    if (reset(tok) < 0) return -1;
    if (import_gpt2(&tok->vocab, &tok->merges, vocab_json, merges_txt, tok->error) < 0) {
        reset(tok);
        return -1;
    }
    return 0;
}

int bpetok_import_hf(BpeTok *tok, const char *tokenizer_json) {
    if (reset(tok) < 0) return -1;
    if (import_hf(&tok->vocab, &tok->merges, tokenizer_json, tok->error) < 0) {
        reset(tok);
        return -1;
    }
    return 0;
}

int bpetok_vocab_size(const BpeTok *tok) { return tok->vocab.size; }
int bpetok_merge_count(const BpeTok *tok) { return tok->merges.count; }

const char *bpetok_version(void) { return BPETOK_VERSION; }
