#pragma once
#include "merges.h"
#include "vocab.h"
#include <stddef.h>

/* Returns a malloc'd array of ids, or NULL with a message in err. */
int  *encode_text(const Vocab *vocab, const MergeList *merges, const char *text,
                  size_t *out_len, char *err);

/* Returns a malloc'd, NUL-terminated string, or NULL with a message in err. */
char *decode_tokens(const Vocab *vocab, const int *ids, size_t len, char *err);
