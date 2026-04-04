#include "vocab.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define MAP_INIT_CAP 512

static unsigned int hash_str(const char *s) {
    unsigned int h = 5381;
    while (*s) h = ((h << 5) + h) ^ (unsigned char)*s++;
    return h;
}

static void map_put(char **keys, int *vals, int cap, char *key, int id) {
    unsigned int h = hash_str(key) % (unsigned)cap;
    while (keys[h]) h = (h + 1) % (unsigned)cap;
    keys[h] = key;
    vals[h] = id;
}

static int map_grow(Vocab *v) {
    int cap = v->map_cap * 2;
    char **keys = calloc((size_t)cap, sizeof(char *));
    int   *vals = malloc((size_t)cap * sizeof(int));
    if (!keys || !vals) { free(keys); free(vals); return -1; }
    for (int i = 0; i < v->map_cap; i++)
        if (v->map_keys[i]) map_put(keys, vals, cap, v->map_keys[i], v->map_vals[i]);
    free(v->map_keys);
    free(v->map_vals);
    v->map_keys = keys;
    v->map_vals = vals;
    v->map_cap  = cap;
    return 0;
}

int vocab_init(Vocab *v) {
    memset(v, 0, sizeof(*v));
    v->map_keys = calloc(MAP_INIT_CAP, sizeof(char *));
    v->map_vals = malloc(MAP_INIT_CAP * sizeof(int));
    if (!v->map_keys || !v->map_vals) { vocab_free(v); return -1; }
    v->map_cap = MAP_INIT_CAP;
    return 0;
}

void vocab_free(Vocab *v) {
    for (int i = 0; i < v->size; i++) free(v->strs[i]);
    free(v->strs);
    free(v->map_keys);
    free(v->map_vals);
    memset(v, 0, sizeof(*v));
}

/* Returns the new id, or -1 if the string is already present or memory runs out. */
int vocab_add(Vocab *v, const char *str) {
    if (vocab_lookup(v, str) >= 0) return -1;
    if (v->size == v->cap) {
        int cap = v->cap ? v->cap * 2 : 512;
        char **strs = realloc(v->strs, (size_t)cap * sizeof(char *));
        if (!strs) return -1;
        v->strs = strs;
        v->cap  = cap;
    }
    if ((v->size + 1) * 2 > v->map_cap && map_grow(v) < 0) return -1;
    char *copy = strdup(str);
    if (!copy) return -1;
    int id = v->size++;
    v->strs[id] = copy;
    map_put(v->map_keys, v->map_vals, v->map_cap, copy, id);
    return id;
}

int vocab_lookup(const Vocab *v, const char *str) {
    if (!v->map_cap) return -1;
    unsigned int h = hash_str(str) % (unsigned)v->map_cap;
    while (v->map_keys[h]) {
        if (strcmp(v->map_keys[h], str) == 0) return v->map_vals[h];
        h = (h + 1) % (unsigned)v->map_cap;
    }
    return -1;
}

const char *vocab_str(const Vocab *v, int id) {
    if (id < 0 || id >= v->size) return NULL;
    return v->strs[id];
}

/* Adds the 256 single-byte tokens as ids 0 to 255. */
int vocab_add_bytes(Vocab *v) {
    char buf[5];
    for (int b = 0; b < 256; b++) {
        snprintf(buf, sizeof(buf), "<%02x>", b);
        if (vocab_add(v, buf) != b) return -1;
    }
    return 0;
}
