# Changelog

All notable changes to this project are documented in this file.

The format follows [Keep a Changelog](https://keepachangelog.com/en/1.1.0/),
and this project uses [Semantic Versioning](https://semver.org/).

## [Unreleased]

## [1.1.0] - 2026-12-26

### Added

- Windows support with MinGW: the build keeps `src/` for quoted includes only, so `src/io.h` no
  longer hides the system `<io.h>`, the tool reads and writes standard input and output as binary,
  and `.bpe` files are written with `\n` line breaks on every system.
- Release workflow that builds and tests `bpetok`, `libbpetok.a` and `bpetok.h` for Linux, macOS and
  Windows, on x86_64 and ARM64, and attaches an archive for each to the release.

### Changed

- CI runs the tests on Linux, macOS and Windows, and only for pushes to `main` and pull requests.
- README timings measured again on the same laptop: training 8,192 tokens takes 1.1 s, importing
  GPT-2 0.07 s and encoding Tiny Shakespeare 0.09 s.

### Fixed

- The C11 badge in the README links to the quick start instead of a missing section.

## [1.0.0] - 2026-04-28

### Added

- Makefile with a sanitizer build, and a small test runner.
- Vocabulary table with a hash map from token to id, starting from the 256 byte tokens.
- Splitting of text into pieces with GPT-2's rule, so merges stay inside words.
- Training of merges from a text file or a folder of text files.
- Encoding by merge rank, and decoding back to the exact input bytes.
- Public API in `include/bpetok.h`, with an error message for every failure.
- Saving and loading vocabularies in the plain text `.bpe` format.
- Import of GPT-2's `vocab.json` and `merges.txt` and of Hugging Face's `tokenizer.json`, with a
  test that compares encoding with GPT-2.
- `bpetok` command line tool with `train`, `encode`, `decode`, `import` and `inspect`.
- Example program in `examples/basic_usage.c`.
- MIT license.
- GitHub Actions workflow that builds and tests with gcc and clang, with and without sanitizers,
  and compares encoding with GPT-2.
- README with badges, a terminal demo, a diagram of how merging works and measured timings.

[Unreleased]: https://github.com/DevBytAmir/bpetok/compare/v1.1.0...HEAD
[1.1.0]: https://github.com/DevBytAmir/bpetok/compare/v1.0.0...v1.1.0
[1.0.0]: https://github.com/DevBytAmir/bpetok/releases/tag/v1.0.0
