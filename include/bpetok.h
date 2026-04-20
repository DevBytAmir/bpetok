#ifndef BPETOK_H
#define BPETOK_H

#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

#define BPETOK_VERSION "1.0.0"

/* A tokenizer: a vocabulary and the merge rules learned for it. */
typedef struct BpeTok BpeTok;

BpeTok     *bpetok_create(void);
void        bpetok_free(BpeTok *tok);

/*
 * Functions that return int give 0 on success and -1 on failure, and
 * functions that return a pointer give NULL on failure. After a failure,
 * bpetok_error() describes what went wrong.
 */
const char *bpetok_error(const BpeTok *tok);

/* Learns a vocabulary of up to vocab_size tokens (at least 256) from a file
   or from every file in a directory, replacing the current one. */
int         bpetok_train(BpeTok *tok, const char *path, int vocab_size);

/* The caller frees the results with bpetok_free_tokens and bpetok_free_string. */
int        *bpetok_encode(BpeTok *tok, const char *text, size_t *out_len);
char       *bpetok_decode(BpeTok *tok, const int *ids, size_t len);
void        bpetok_free_tokens(int *ids);
void        bpetok_free_string(char *str);

/* Saves to and loads from bpetok's own .bpe text format. */
int         bpetok_save(BpeTok *tok, const char *path);
int         bpetok_load(BpeTok *tok, const char *path);

/* Loads a byte-level BPE vocabulary from GPT-2's vocab.json and merges.txt,
   or from a Hugging Face tokenizer.json. */
int         bpetok_import_gpt2(BpeTok *tok, const char *vocab_json, const char *merges_txt);
int         bpetok_import_hf(BpeTok *tok, const char *tokenizer_json);

int         bpetok_vocab_size(const BpeTok *tok);
int         bpetok_merge_count(const BpeTok *tok);

const char *bpetok_version(void);

#ifdef __cplusplus
}
#endif

#endif
