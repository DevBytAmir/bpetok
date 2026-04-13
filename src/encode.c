#include "encode.h"
#include "error.h"
#include "pretok.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* Applies the lowest-ranked merge that fits, again and again, inside one piece. */
static size_t merge_piece(const MergeList *merges, int *ids, size_t n) {
    while (n > 1) {
        int best = -1;
        for (size_t i = 0; i + 1 < n; i++) {
            int rank = merges_rank(merges, ids[i], ids[i + 1]);
            if (rank >= 0 && (best < 0 || rank < best)) best = rank;
        }
        if (best < 0) break;
        const MergeRule *rule = &merges->rules[best];
        size_t k = 0;
        for (size_t i = 0; i < n;) {
            if (i + 1 < n && ids[i] == rule->left && ids[i + 1] == rule->right) {
                ids[k++] = rule->result;
                i += 2;
            } else {
                ids[k++] = ids[i++];
            }
        }
        n = k;
    }
    return n;
}

int *encode_text(const Vocab *vocab, const MergeList *merges, const char *text,
                 size_t *out_len, char *err) {
    int byte_ids[256];
    char buf[5];
    for (int b = 0; b < 256; b++) {
        snprintf(buf, sizeof(buf), "<%02x>", b);
        byte_ids[b] = vocab_lookup(vocab, buf);
    }

    size_t len = strlen(text);
    int *ids = malloc((len + 1) * sizeof(int));
    if (!ids) { set_error(err, "out of memory"); return NULL; }

    size_t n = 0;
    for (size_t pos = 0; pos < len;) {
        size_t piece = pretok_piece(text + pos, len - pos);
        size_t start = n;
        for (size_t i = 0; i < piece; i++) {
            unsigned char b = (unsigned char)text[pos + i];
            if (byte_ids[b] < 0) {
                free(ids);
                set_error(err, "the vocabulary has no token for byte 0x%02x", b);
                return NULL;
            }
            ids[n++] = byte_ids[b];
        }
        n = start + merge_piece(merges, ids + start, n - start);
        pos += piece;
    }
    *out_len = n;
    return ids;
}

static int hex_value(char c) {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    return -1;
}

/* Writes the bytes of one token to out (when not NULL) and returns how many there are. */
static size_t token_bytes(const char *s, char *out) {
    size_t n = 0;
    while (*s) {
        int hi, lo;
        if (s[0] == '<' && (hi = hex_value(s[1])) >= 0 && (lo = hex_value(s[2])) >= 0 && s[3] == '>') {
            if (out) out[n] = (char)(hi * 16 + lo);
            s += 4;
        } else {
            if (out) out[n] = *s;
            s++;
        }
        n++;
    }
    return n;
}

char *decode_tokens(const Vocab *vocab, const int *ids, size_t len, char *err) {
    size_t total = 0;
    for (size_t i = 0; i < len; i++) {
        const char *s = vocab_str(vocab, ids[i]);
        if (!s) { set_error(err, "unknown token id %d", ids[i]); return NULL; }
        total += token_bytes(s, NULL);
    }
    char *out = malloc(total + 1);
    if (!out) { set_error(err, "out of memory"); return NULL; }
    size_t pos = 0;
    for (size_t i = 0; i < len; i++) pos += token_bytes(vocab_str(vocab, ids[i]), out + pos);
    out[pos] = '\0';
    return out;
}
