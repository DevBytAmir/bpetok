#include "io.h"
#include "error.h"
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/*
 * Format, one item per line:
 *   bpetok 1
 *   vocab <n>
 *   <n> lines of "<id> <token>"
 *   merges <m>
 *   <m> lines of "<left id> <right id> <result id>"
 */
#define MAGIC "bpetok 1"

int io_save(const Vocab *vocab, const MergeList *merges, const char *path, char *err) {
    for (int i = 0; i < vocab->size; i++) {
        if (strpbrk(vocab->strs[i], "\r\n")) {
            set_error(err, "token %d contains a line break and cannot be saved", i);
            return -1;
        }
    }
    FILE *f = fopen(path, "wb");
    if (!f) { set_error(err, "cannot write %s: %s", path, strerror(errno)); return -1; }
    fprintf(f, "%s\nvocab %d\n", MAGIC, vocab->size);
    for (int i = 0; i < vocab->size; i++) fprintf(f, "%d %s\n", i, vocab->strs[i]);
    fprintf(f, "merges %d\n", merges->count);
    for (int i = 0; i < merges->count; i++) {
        const MergeRule *r = &merges->rules[i];
        fprintf(f, "%d %d %d\n", r->left, r->right, r->result);
    }
    if (fclose(f) != 0) { set_error(err, "cannot write %s", path); return -1; }
    return 0;
}

/* Reads one line without its line break; returns NULL at end of file or if it is too long. */
static char *read_line(FILE *f, char *buf, size_t size) {
    if (!fgets(buf, (int)size, f)) return NULL;
    size_t n = strlen(buf);
    if (n == size - 1 && buf[n - 1] != '\n' && !feof(f)) return NULL;
    while (n > 0 && (buf[n - 1] == '\n' || buf[n - 1] == '\r')) buf[--n] = '\0';
    return buf;
}

int io_load(Vocab *vocab, MergeList *merges, const char *path, char *err) {
    FILE *f = fopen(path, "rb");
    if (!f) { set_error(err, "cannot open %s: %s", path, strerror(errno)); return -1; }

    char line[16384];
    int  n, m, line_no = 1;
    if (!read_line(f, line, sizeof(line)) || strcmp(line, MAGIC) != 0) {
        set_error(err, "%s is not a bpetok vocabulary", path);
        goto fail;
    }
    line_no++;
    if (!read_line(f, line, sizeof(line)) || sscanf(line, "vocab %d", &n) != 1 || n < 0) goto bad_line;

    for (int i = 0; i < n; i++) {
        line_no++;
        char *end;
        if (!read_line(f, line, sizeof(line))) goto bad_line;
        long id = strtol(line, &end, 10);
        if (end == line || *end != ' ' || end[1] == '\0' || id != i) goto bad_line;
        if (vocab_add(vocab, end + 1) != i) {
            set_error(err, "%s line %d: duplicate token", path, line_no);
            goto fail;
        }
    }

    line_no++;
    if (!read_line(f, line, sizeof(line)) || sscanf(line, "merges %d", &m) != 1 || m < 0) goto bad_line;
    for (int i = 0; i < m; i++) {
        line_no++;
        int l, r, res;
        if (!read_line(f, line, sizeof(line)) || sscanf(line, "%d %d %d", &l, &r, &res) != 3) goto bad_line;
        if (!vocab_str(vocab, l) || !vocab_str(vocab, r) || !vocab_str(vocab, res)) goto bad_line;
        if (merges_add(merges, l, r, res) < 0) { set_error(err, "out of memory"); goto fail; }
    }
    fclose(f);
    return 0;

bad_line:
    set_error(err, "%s line %d: unexpected content", path, line_no);
fail:
    fclose(f);
    return -1;
}
