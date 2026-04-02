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
