#pragma once
#include "merges.h"
#include "vocab.h"

/*
 * Learns merges from a text file, or from every regular file in a directory,
 * until the vocabulary has `vocab_size` tokens or no pair occurs any more.
 * `vocab` and `merges` must be empty. Returns 0, or -1 with a message in err.
 */
int train_bpe(Vocab *vocab, MergeList *merges, const char *path, int vocab_size, char *err);
