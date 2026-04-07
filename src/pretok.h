#pragma once
#include <stddef.h>

/*
 * Length of the piece that starts at `text`, following GPT-2's split rule:
 * contractions ('s 't 're 've 'm 'll 'd), then runs of letters, digits or
 * other symbols with at most one leading space, then whitespace. Merges never
 * cross a piece boundary. Every byte from 0x80 up counts as a letter, which
 * is how non-ASCII text is handled without a Unicode table.
 */
size_t pretok_piece(const char *text, size_t len);
