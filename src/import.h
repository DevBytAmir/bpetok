#pragma once
#include "merges.h"
#include "vocab.h"

/*
 * Loaders for byte-level BPE vocabularies written by other tools: GPT-2's
 * vocab.json and merges.txt, and a Hugging Face tokenizer.json. Token
 * strings are converted from GPT-2's printable byte alphabet (where a space
 * is shown as "Ġ") to bytes. Both return 0, or -1 with a message in err.
 */
int import_gpt2(Vocab *vocab, MergeList *merges, const char *vocab_path,
                const char *merges_path, char *err);
int import_hf(Vocab *vocab, MergeList *merges, const char *path, char *err);
