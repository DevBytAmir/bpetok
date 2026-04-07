# bpetok

A byte pair encoding (BPE) tokenizer written in C11.

## Building

You need a C11 compiler and `make`.

```sh
make                 # builds libbpetok.a
make test            # builds and runs the tests
make SANITIZE=1 test # the same with AddressSanitizer and UndefinedBehaviorSanitizer
make clean
```

Run `make clean` when switching between a normal and a sanitizer build.

## How it works

**Tokens are bytes.** The vocabulary starts with the 256 possible byte values, so every input can be
encoded. Inside the library a token is written as one `<xx>` chunk per byte, so the token for "hi"
is `<68><69>`. This keeps tokens printable even when they hold part of a UTF-8 character.

**Text is split into pieces first.** Before merging, text is cut into pieces with GPT-2's rule: a
contraction such as `'s` or `'ll`, a run of letters, digits or other symbols with at most one
leading space, or a run of whitespace. "Hello world, it's" becomes `Hello`, ` world`, `,`, ` it`,
`'s`. Merges never cross a piece boundary, so a token never joins the end of one word to the start
of the next.
