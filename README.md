<div align="center">

# bpetok

### A byte pair encoding tokenizer in C that matches GPT-2 token for token

[![CI](https://img.shields.io/github/actions/workflow/status/DevBytAmir/bpetok/ci.yml?branch=main&style=for-the-badge&label=CI&labelColor=1a1a1a)](https://github.com/DevBytAmir/bpetok/actions/workflows/ci.yml)
[![Version](https://img.shields.io/github/v/tag/DevBytAmir/bpetok?style=for-the-badge&label=Version&color=FF8C00&labelColor=1a1a1a)](CHANGELOG.md)
[![License: MIT](https://img.shields.io/badge/License-MIT-3DDC97?style=for-the-badge&labelColor=1a1a1a)](LICENSE)
<br/>
[![C11](https://img.shields.io/badge/C11-no%20dependencies*-A8B9CC?style=for-the-badge&logo=c&logoColor=white&labelColor=1a1a1a)](#quick-start)
[![GPT-2](https://img.shields.io/badge/GPT--2-same%20ids%20as%20tiktoken-2f6f9f?style=for-the-badge&labelColor=1a1a1a)](#gpt-2-and-hugging-face-vocabularies)
[![Sanitizers](https://img.shields.io/badge/ASan%20%2B%20UBSan-clean-1f7a5a?style=for-the-badge&labelColor=1a1a1a)](#testing)

bpetok learns a byte pair encoding vocabulary from plain text, turns text into token ids and back,
and loads the byte-level vocabularies of GPT-2 and Hugging Face tokenizers. With GPT-2's
vocabulary it produces exactly the ids of OpenAI's own tokenizer. It is a static library with one
header and a command line tool.

</div>

<p align="center">
  <picture>
    <source media="(prefers-color-scheme: dark)" srcset="assets/terminal-dark.svg">
    <img alt="Importing GPT-2, encoding and decoding a sentence, then training on Shakespeare" src="assets/terminal-light.svg" width="820">
  </picture>
</p>

<sub>\* The only dependency, [cJSON](https://github.com/DaveGamble/cJSON), is included in
`third_party/`.</sub>

## Contents

1. [Features](#features)
2. [Download](#download)
3. [Quick start](#quick-start)
4. [Command line](#command-line)
5. [Library](#library)
6. [How it works](#how-it-works)
7. [GPT-2 and Hugging Face vocabularies](#gpt-2-and-hugging-face-vocabularies)
8. [The .bpe format](#the-bpe-format)
9. [Performance](#performance)
10. [Testing](#testing)
11. [Limitations](#limitations)
12. [Project layout](#project-layout)
13. [License](#license)

## Features

| | |
|---|---|
| **Training** | Learns merges from a text file or a folder of text files, up to any vocabulary size. The same input always gives the same vocabulary. |
| **Byte level** | Starts from the 256 byte values, so any input can be encoded and there is never an unknown token. |
| **GPT-2 splitting** | Cuts text into words and symbols before merging, so a token never joins the end of one word to the next. |
| **Import** | Reads GPT-2's `vocab.json` and `merges.txt` and Hugging Face's `tokenizer.json`, and encodes with them exactly like the originals. |
| **Readable format** | Saves vocabularies as plain text that is easy to inspect and diff. |
| **Errors** | Every function that can fail says why, for example `cannot open corpus.txt: No such file or directory`. |

## Download

Each release has the `bpetok` tool, `libbpetok.a` and `bpetok.h` built for Linux, macOS and Windows,
on x86_64 and ARM64. Download the archive for your system from the
[latest release](https://github.com/DevBytAmir/bpetok/releases/latest):

```sh
tar -xzf bpetok-linux-x86_64.tar.gz
./bpetok-linux-x86_64/bpetok --version
```

## Quick start

You need a C11 compiler and `make`. On Windows, use the UCRT64 shell of
[MSYS2](https://www.msys2.org/) and install them with `pacman -S make mingw-w64-ucrt-x86_64-gcc`.

```sh
git clone https://github.com/DevBytAmir/bpetok.git
cd bpetok
make         # builds libbpetok.a, the bpetok tool and the example
make test    # runs the tests

./bpetok train README.md --vocab-size 400 --output readme.bpe
./bpetok encode --text "byte pair encoding" --vocab readme.bpe
```

## Command line

```sh
# Learn a vocabulary of 8,192 tokens
bpetok train corpus.txt --vocab-size small --output my.bpe
bpetok train ./texts/ --vocab-size 32000 --output my.bpe

# Encode text from a file, from standard input, or given directly
bpetok encode notes.txt --vocab my.bpe
echo "hello world" | bpetok encode - --vocab my.bpe
bpetok encode --text "hello world" --vocab my.bpe --output ids.txt

# Decode token ids back to text
bpetok decode ids.txt --vocab my.bpe

# Convert GPT-2 or Hugging Face files to a .bpe vocabulary
bpetok import --gpt2 vocab.json merges.txt --output gpt2.bpe
bpetok import --hf tokenizer.json --output model.bpe

# Show the size of a vocabulary and its last learned tokens
bpetok inspect my.bpe --last 10
```

| Preset | Vocabulary size |
|---|---|
| `small` | 8,192 |
| `gpt2` | 50,257 |
| `large` | 65,536 |

A folder is read one level deep: every regular file in it, not its subfolders.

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

| Function | What it does |
|---|---|
| `bpetok_train` | Learns a vocabulary from a file or folder |
| `bpetok_save`, `bpetok_load` | Writes or reads a `.bpe` file |
| `bpetok_import_gpt2`, `bpetok_import_hf` | Loads GPT-2 or Hugging Face files |
| `bpetok_encode`, `bpetok_decode` | Text to ids and back |
| `bpetok_vocab_size`, `bpetok_merge_count` | Size of the loaded vocabulary |
| `bpetok_error` | Why the last call failed |

Functions that return `int` give 0 on success and -1 on failure, and functions that return a
pointer give `NULL` on failure. The full API is in [`include/bpetok.h`](include/bpetok.h), and
[`examples/basic_usage.c`](examples/basic_usage.c) is a complete program. To use the library in
another project:

```sh
cc my_program.c -Ipath/to/bpetok/include path/to/bpetok/libbpetok.a -o my_program
```

## How it works

<p align="center">
  <picture>
    <source media="(prefers-color-scheme: dark)" srcset="assets/how-it-works-dark.svg">
    <img alt="The sentence is split into pieces, the piece ' tokenizer' starts as ten bytes and is merged eight times by rank into ' token' and 'izer', and the pieces become GPT-2 ids" src="assets/how-it-works-light.svg" width="820">
  </picture>
</p>

**Tokens are bytes.** The vocabulary starts with the 256 possible byte values. Inside the library a
token is written as one `<xx>` chunk per byte, so the token for "hi" is `<68><69>`. This keeps tokens
printable even when they hold part of a UTF-8 character.

**Text is split into pieces first.** Text is cut with GPT-2's rule: a contraction such as `'s` or
`'ll`, a run of letters, digits or other symbols with at most one leading space, or a run of
whitespace. "Hello world, it's" becomes `Hello`, ` world`, `,`, ` it`, `'s`. Merges never cross a
piece boundary.

**Training.** Each distinct piece is counted once with its frequency. The most frequent pair of
adjacent tokens becomes a new token, every occurrence of that pair is replaced, and only the pair
counts next to each replacement are updated. A heap keeps the best pair cheap to find, and ties go
to the pair with the lower ids, so the same input always gives the same vocabulary.

**Encoding.** Each piece starts as bytes. The merge with the lowest rank (the one learned first)
that fits anywhere in the piece is applied, then the next, until none fits. The diagram above shows
the eight merges that turn ` tokenizer` into ` token` and `izer`. Decoding joins the bytes of each
token.

## GPT-2 and Hugging Face vocabularies

GPT-2's files show every byte as a printable character, so a space appears as `Ġ`. On import,
tokens are converted back to bytes, and ids and merge order are kept as they are.

```sh
curl -LO https://huggingface.co/openai-community/gpt2/resolve/main/vocab.json
curl -LO https://huggingface.co/openai-community/gpt2/resolve/main/merges.txt
bpetok import --gpt2 vocab.json merges.txt --output gpt2.bpe
```

The whole of Tiny Shakespeare (1.1 MB) encodes to the same 338,025 ids as OpenAI's tiktoken, and so
did text in Finnish, Japanese and emoji. A Hugging Face `tokenizer.json` is accepted when it is
byte-level BPE; its added tokens, such as `<|endoftext|>`, are kept as they are.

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

## Performance

Measured on an Intel Core i9-13900H laptop with the default `-O2` build, one thread.

| Task | Time |
|---|---|
| Train 8,192 tokens on Tiny Shakespeare (1.1 MB) | 1.1 s |
| Import GPT-2 (50,257 tokens, 50,000 merges) | 0.07 s |
| Encode Tiny Shakespeare with GPT-2, including loading the vocabulary | 0.09 s |

## Testing

```sh
make test              # 35 tests in 7 programs, one per module
make SANITIZE=1 test   # the same with AddressSanitizer and UndefinedBehaviorSanitizer
```

Run `make clean` when switching between a normal and a sanitizer build. A further test compares
encoding with GPT-2 when its files are present:

```sh
mkdir gpt2 && cd gpt2
curl -LO https://huggingface.co/openai-community/gpt2/resolve/main/vocab.json
curl -LO https://huggingface.co/openai-community/gpt2/resolve/main/merges.txt
cd .. && BPETOK_GPT2_DIR=gpt2 make test
```

On every push to `main` and every pull request, CI runs the tests with gcc and clang on Linux and
with clang on macOS, each with and without sanitizers, and with gcc on Windows. It also runs the
GPT-2 comparison.

## Limitations

- Character classes are decided per byte: every byte from 0x80 up counts as a letter. For GPT-2
  this matched OpenAI's tokenizer on every text tested, but text with non-ASCII digits or
  punctuation can split differently.
- Encoding always uses GPT-2's splitting rule. Tokenizers built with a different rule, such as
  those of GPT-4 or Llama 3, import fine but will not encode exactly as the original.
- Input text is a C string, so it cannot contain a zero byte.
- Training keeps every distinct piece of the corpus in memory.

## Project layout

```
include/bpetok.h      public API
src/vocab.c           token table with a hash map from token to id
src/pretok.c          GPT-2 style splitting of text into pieces
src/merges.c          merge rules with a lookup from pair to rank
src/train.c           training
src/encode.c          encoding and decoding
src/io.c              the .bpe format
src/import.c          GPT-2 and Hugging Face import
src/bpetok.c          the public API
src/cli.c             the bpetok tool
tests/                one test program per module, plus the GPT-2 comparison
examples/             a complete example program
assets/               images for this README
third_party/cjson/    cJSON 1.7.19
```

## License

MIT, see [LICENSE](LICENSE). cJSON is also under the MIT license.
