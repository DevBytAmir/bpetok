# bpetok

A byte pair encoding (BPE) tokenizer written in C11. It learns a vocabulary from plain text, turns
text into token ids and back, and can load the byte-level vocabularies of GPT-2 and Hugging Face
tokenizers. With GPT-2's vocabulary it gives the same token ids as GPT-2's own tokenizer.

It builds into a static library with one public header. The only dependency is
[cJSON](https://github.com/DaveGamble/cJSON), which is included in `third_party/`.

## Building

You need a C11 compiler and `make`.

```sh
make                 # builds libbpetok.a
make test            # builds and runs the tests
make SANITIZE=1 test # the same with AddressSanitizer and UndefinedBehaviorSanitizer
make clean
```

Run `make clean` when switching between a normal and a sanitizer build.

To check encoding against GPT-2, download its `vocab.json` and `merges.txt` into a folder and point
the tests at it:

```sh
mkdir gpt2
curl -L -o gpt2/vocab.json https://huggingface.co/openai-community/gpt2/resolve/main/vocab.json
curl -L -o gpt2/merges.txt https://huggingface.co/openai-community/gpt2/resolve/main/merges.txt
BPETOK_GPT2_DIR=gpt2 make test
```

## Library

```c
#include "bpetok.h"

BpeTok *tok = bpetok_create();

if (bpetok_train(tok, "corpus.txt", 8192) < 0 || bpetok_save(tok, "my.bpe") < 0)
    fprintf(stderr, "%s\n", bpetok_error(tok));

size_t n;
int  *ids  = bpetok_encode(tok, "hello world", &n);
char *text = bpetok_decode(tok, ids, n);

bpetok_free_tokens(ids);
bpetok_free_string(text);
bpetok_free(tok);
```

A vocabulary can also come from `bpetok_load` (a `.bpe` file), `bpetok_import_gpt2` or
`bpetok_import_hf`. Functions that return `int` give 0 on success and -1 on failure, functions that
return a pointer give `NULL` on failure, and `bpetok_error` then says what went wrong. The full API
is in [`include/bpetok.h`](include/bpetok.h).

To use the library in another project:

```sh
cc my_program.c -Ipath/to/bpetok/include path/to/bpetok/libbpetok.a -o my_program
```

## How it works

**Tokens are bytes.** The vocabulary starts with the 256 possible byte values, so every input can be
encoded. Inside the library a token is written as one `<xx>` chunk per byte, so the token for "hi"
is `<68><69>`. This keeps tokens printable even when they hold part of a UTF-8 character.

**Text is split into pieces first.** Before merging, text is cut into pieces with GPT-2's rule: a
contraction such as `'s` or `'ll`, a run of letters, digits or other symbols with at most one
leading space, or a run of whitespace. "Hello world, it's" becomes `Hello`, ` world`, `,`, ` it`,
`'s`. Merges never cross a piece boundary, so a token never joins the end of one word to the start
of the next.

**Training.** Each distinct piece is counted once with its frequency. The most frequent pair of
adjacent tokens across all pieces becomes a new token, every occurrence of that pair is replaced,
and the pair counts next to it are updated. This repeats until the vocabulary reaches the requested
size or no pair is left. A heap keeps the best pair cheap to find, and ties go to the pair with the
lower ids, so the same input always gives the same vocabulary. On a laptop, 1.1 MB of Shakespeare
trains to 8,192 tokens in about 2 seconds.

**Encoding.** Each piece starts as bytes. The merge with the lowest rank (the one learned first)
that fits anywhere in the piece is applied, then the next, until none fits. Decoding joins the
bytes of each token.

**GPT-2 and Hugging Face vocabularies.** These files show every byte as a printable character, so a
space appears as `Ġ`. On import, tokens are converted back to bytes, and ids and merge order are
kept as they are. A tokenizer is only accepted if it is byte-level BPE.

## The .bpe format

```
bpetok 1
vocab 258
0 <00>
...
256 <74><68>
257 <74><68><65>
merges 2
116 104 256
256 101 257
```

The header, then one line per token (`id token`), then one line per merge (`left right result`) in
the order the merges were learned.

## Limitations

- Character classes are decided per byte: every byte from 0x80 up counts as a letter. For GPT-2
  this matched OpenAI's tokenizer on every text tested, but text with non-ASCII digits or
  punctuation can split differently.
- Encoding always uses GPT-2's splitting rule. Tokenizers built with a different rule, such as
  those of GPT-4 or Llama 3, import fine but will not encode exactly as the original.
- Input text is a C string, so it cannot contain a zero byte.
- Training keeps every distinct piece of the corpus in memory.
