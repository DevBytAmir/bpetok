#pragma once
#include <stddef.h>

/*
 * Token strings use one "<xx>" chunk per byte (lower-case hex), so a merged
 * token is the concatenation of its parts: "h" + "i" is "<68><69>".
 * Special tokens loaded from other formats are kept as plain text.
 */
typedef struct {
    char **strs;
    int    size;
    int    cap;
    char **map_keys;
    int   *map_vals;
    int    map_cap;
} Vocab;

int         vocab_init(Vocab *v);
void        vocab_free(Vocab *v);
int         vocab_add(Vocab *v, const char *str);
int         vocab_lookup(const Vocab *v, const char *str);
const char *vocab_str(const Vocab *v, int id);
int         vocab_add_bytes(Vocab *v);
