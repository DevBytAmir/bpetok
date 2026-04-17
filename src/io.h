#pragma once
#include "merges.h"
#include "vocab.h"

/* Save and load the .bpe text format. Both return 0, or -1 with a message in err. */
int io_save(const Vocab *vocab, const MergeList *merges, const char *path, char *err);
int io_load(Vocab *vocab, MergeList *merges, const char *path, char *err);
