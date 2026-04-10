#include "train.h"
#include "error.h"
#include "pretok.h"
#include <dirent.h>
#include <errno.h>
#include <limits.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

/* ---- distinct pieces of the corpus and how often each occurs ---- */

typedef struct {
    char  *text;
    size_t len;
    long   freq;
} Piece;

typedef struct {
    Piece *pieces;
    int    count;
    int    cap;
    int   *slots;
    int    slot_cap;
} PieceCounts;

static unsigned int hash_bytes(const char *s, size_t len) {
    unsigned int h = 5381;
    for (size_t i = 0; i < len; i++) h = ((h << 5) + h) ^ (unsigned char)s[i];
    return h;
}

static int counts_init(PieceCounts *pc) {
    memset(pc, 0, sizeof(*pc));
    pc->slot_cap = 4096;
    pc->slots = malloc((size_t)pc->slot_cap * sizeof(int));
    if (!pc->slots) return -1;
    memset(pc->slots, -1, (size_t)pc->slot_cap * sizeof(int));
    return 0;
}

static void counts_free(PieceCounts *pc) {
    for (int i = 0; i < pc->count; i++) free(pc->pieces[i].text);
    free(pc->pieces);
    free(pc->slots);
}

static int counts_grow(PieceCounts *pc) {
    int cap = pc->slot_cap * 2;
    int *slots = malloc((size_t)cap * sizeof(int));
    if (!slots) return -1;
    memset(slots, -1, (size_t)cap * sizeof(int));
    for (int i = 0; i < pc->count; i++) {
        unsigned int h = hash_bytes(pc->pieces[i].text, pc->pieces[i].len) % (unsigned)cap;
        while (slots[h] >= 0) h = (h + 1) % (unsigned)cap;
        slots[h] = i;
    }
    free(pc->slots);
    pc->slots    = slots;
    pc->slot_cap = cap;
    return 0;
}

static int counts_add(PieceCounts *pc, const char *s, size_t len) {
    unsigned int h = hash_bytes(s, len) % (unsigned)pc->slot_cap;
    while (pc->slots[h] >= 0) {
        Piece *p = &pc->pieces[pc->slots[h]];
        if (p->len == len && memcmp(p->text, s, len) == 0) { p->freq++; return 0; }
        h = (h + 1) % (unsigned)pc->slot_cap;
    }
    if (pc->count == pc->cap) {
        int cap = pc->cap ? pc->cap * 2 : 1024;
        Piece *pieces = realloc(pc->pieces, (size_t)cap * sizeof(Piece));
        if (!pieces) return -1;
        pc->pieces = pieces;
        pc->cap    = cap;
    }
    char *copy = malloc(len);
    if (!copy) return -1;
    memcpy(copy, s, len);
    pc->pieces[pc->count] = (Piece){ copy, len, 1 };
    pc->slots[h] = pc->count++;
    if (pc->count * 2 > pc->slot_cap) return counts_grow(pc);
    return 0;
}

static int count_file(PieceCounts *pc, const char *path, char *err) {
    FILE *f = fopen(path, "rb");
    if (!f) { set_error(err, "cannot open %s: %s", path, strerror(errno)); return -1; }
    char  *buf = NULL;
    size_t len = 0, cap = 0, n;
    char   chunk[65536];
    while ((n = fread(chunk, 1, sizeof(chunk), f)) > 0) {
        if (len + n > cap) {
            cap = (len + n) * 2;
            char *grown = realloc(buf, cap);
            if (!grown) { free(buf); fclose(f); set_error(err, "out of memory"); return -1; }
            buf = grown;
        }
        memcpy(buf + len, chunk, n);
        len += n;
    }
    int failed = ferror(f);
    fclose(f);
    if (failed) { free(buf); set_error(err, "cannot read %s", path); return -1; }

    for (size_t pos = 0; pos < len;) {
        size_t piece = pretok_piece(buf + pos, len - pos);
        if (counts_add(pc, buf + pos, piece) < 0) {
            free(buf);
            set_error(err, "out of memory");
            return -1;
        }
        pos += piece;
    }
    free(buf);
    return 0;
}

static int count_path(PieceCounts *pc, const char *path, char *err) {
    struct stat st;
    if (stat(path, &st) < 0) { set_error(err, "cannot open %s: %s", path, strerror(errno)); return -1; }
    if (!S_ISDIR(st.st_mode)) return count_file(pc, path, err);

    DIR *dir = opendir(path);
    if (!dir) { set_error(err, "cannot open %s: %s", path, strerror(errno)); return -1; }
    struct dirent *e;
    int rc = 0;
    while (rc == 0 && (e = readdir(dir))) {
        if (e->d_name[0] == '.') continue;
        char full[PATH_MAX];
        snprintf(full, sizeof(full), "%s/%s", path, e->d_name);
        if (stat(full, &st) == 0 && S_ISREG(st.st_mode)) rc = count_file(pc, full, err);
    }
    closedir(dir);
    return rc;
}

/* ---- pair counts, with a max-heap that may hold outdated entries ---- */

typedef struct {
    int  left, right;
    long count;
} Pair;

typedef struct {
    Pair *slots;
    char *used;
    int   cap;
    int   size;
    Pair *heap;
    int   heap_len;
    int   heap_cap;
} PairCounts;

static unsigned int pair_hash(int l, int r, int cap) {
    return ((unsigned int)l * 2654435761u ^ (unsigned int)r * 2246822519u) % (unsigned int)cap;
}

static int pairs_init(PairCounts *pc) {
    memset(pc, 0, sizeof(*pc));
    pc->cap   = 1 << 14;
    pc->slots = malloc((size_t)pc->cap * sizeof(Pair));
    pc->used  = calloc((size_t)pc->cap, 1);
    return pc->slots && pc->used ? 0 : -1;
}

static void pairs_free(PairCounts *pc) {
    free(pc->slots);
    free(pc->used);
    free(pc->heap);
}

static Pair *pairs_slot(PairCounts *pc, int l, int r) {
    unsigned int h = pair_hash(l, r, pc->cap);
    while (pc->used[h] && (pc->slots[h].left != l || pc->slots[h].right != r))
        h = (h + 1) % (unsigned int)pc->cap;
    if (!pc->used[h]) {
        pc->used[h]  = 1;
        pc->slots[h] = (Pair){ l, r, 0 };
        pc->size++;
    }
    return &pc->slots[h];
}

static int pairs_grow(PairCounts *pc) {
    PairCounts bigger = *pc;
    bigger.cap   = pc->cap * 2;
    bigger.size  = 0;
    bigger.slots = malloc((size_t)bigger.cap * sizeof(Pair));
    bigger.used  = calloc((size_t)bigger.cap, 1);
    if (!bigger.slots || !bigger.used) { free(bigger.slots); free(bigger.used); return -1; }
    for (int i = 0; i < pc->cap; i++)
        if (pc->used[i])
            pairs_slot(&bigger, pc->slots[i].left, pc->slots[i].right)->count = pc->slots[i].count;
    free(pc->slots);
    free(pc->used);
    *pc = bigger;
    return 0;
}

/* Higher count first; ties go to the lower ids so training is deterministic. */
static int ranks_before(const Pair *a, const Pair *b) {
    if (a->count != b->count) return a->count > b->count;
    if (a->left != b->left) return a->left < b->left;
    return a->right < b->right;
}

static int heap_push(PairCounts *pc, Pair p) {
    if (pc->heap_len == pc->heap_cap) {
        int cap = pc->heap_cap ? pc->heap_cap * 2 : 4096;
        Pair *heap = realloc(pc->heap, (size_t)cap * sizeof(Pair));
        if (!heap) return -1;
        pc->heap     = heap;
        pc->heap_cap = cap;
    }
    int i = pc->heap_len++;
    while (i > 0 && ranks_before(&p, &pc->heap[(i - 1) / 2])) {
        pc->heap[i] = pc->heap[(i - 1) / 2];
        i = (i - 1) / 2;
    }
    pc->heap[i] = p;
    return 0;
}

static Pair heap_pop(PairCounts *pc) {
    Pair top  = pc->heap[0];
    Pair last = pc->heap[--pc->heap_len];
    int  i = 0;
    for (;;) {
        int child = 2 * i + 1;
        if (child >= pc->heap_len) break;
        if (child + 1 < pc->heap_len && ranks_before(&pc->heap[child + 1], &pc->heap[child])) child++;
        if (!ranks_before(&pc->heap[child], &last)) break;
        pc->heap[i] = pc->heap[child];
        i = child;
    }
    if (pc->heap_len > 0) pc->heap[i] = last;
    return top;
}

static int pairs_add(PairCounts *pc, int l, int r, long delta) {
    if ((pc->size + 1) * 2 > pc->cap && pairs_grow(pc) < 0) return -1;
    Pair *p = pairs_slot(pc, l, r);
    p->count += delta;
    return delta > 0 ? heap_push(pc, *p) : 0;
}

/* The most frequent pair, or count 0 when none is left. */
static Pair pairs_best(PairCounts *pc) {
    while (pc->heap_len > 0) {
        Pair top = heap_pop(pc);
        long now = pairs_slot(pc, top.left, top.right)->count;
        if (now == top.count && now > 0) return top;
        if (now > 0 && now < top.count) heap_push(pc, (Pair){ top.left, top.right, now });
    }
    return (Pair){ -1, -1, 0 };
}

/* ---- training ---- */

typedef struct {
    int *ids;
    int  len;
    long freq;
} Word;

static int merge_words(Word *words, int count, PairCounts *pc, Pair best, int id) {
    for (int w = 0; w < count; w++) {
        Word *word = &words[w];
        int  *ids  = word->ids;
        long  f    = word->freq;
        int   k    = 0;
        for (int j = 0; j < word->len;) {
            if (j + 1 < word->len && ids[j] == best.left && ids[j + 1] == best.right) {
                if (k > 0 && (pairs_add(pc, ids[k - 1], best.left, -f) < 0 ||
                              pairs_add(pc, ids[k - 1], id, f) < 0))
                    return -1;
                if (j + 2 < word->len && (pairs_add(pc, best.right, ids[j + 2], -f) < 0 ||
                                          pairs_add(pc, id, ids[j + 2], f) < 0))
                    return -1;
                ids[k++] = id;
                j += 2;
            } else {
                ids[k++] = ids[j++];
            }
        }
        word->len = k;
    }
    pairs_slot(pc, best.left, best.right)->count = 0;
    return 0;
}

static char *join(const char *a, const char *b) {
    size_t la = strlen(a), lb = strlen(b);
    char *s = malloc(la + lb + 1);
    if (!s) return NULL;
    memcpy(s, a, la);
    memcpy(s + la, b, lb + 1);
    return s;
}

int train_bpe(Vocab *vocab, MergeList *merges, const char *path, int vocab_size, char *err) {
    if (vocab_add_bytes(vocab) < 0) { set_error(err, "out of memory"); return -1; }

    PieceCounts counts;
    if (counts_init(&counts) < 0) { set_error(err, "out of memory"); return -1; }
    if (count_path(&counts, path, err) < 0) { counts_free(&counts); return -1; }

    int         rc    = -1;
    Word       *words = calloc((size_t)counts.count + 1, sizeof(Word));
    PairCounts  pairs;
    if (pairs_init(&pairs) < 0 || !words) goto out_of_memory;

    for (int i = 0; i < counts.count; i++) {
        Piece *p = &counts.pieces[i];
        words[i].ids  = malloc(p->len * sizeof(int));
        words[i].len  = (int)p->len;
        words[i].freq = p->freq;
        if (!words[i].ids) goto out_of_memory;
        for (size_t j = 0; j < p->len; j++) words[i].ids[j] = (unsigned char)p->text[j];
        for (size_t j = 0; j + 1 < p->len; j++)
            if (pairs_add(&pairs, words[i].ids[j], words[i].ids[j + 1], p->freq) < 0) goto out_of_memory;
    }

    while (vocab->size < vocab_size) {
        Pair best = pairs_best(&pairs);
        if (best.count == 0) break;
        char *str = join(vocab_str(vocab, best.left), vocab_str(vocab, best.right));
        if (!str) goto out_of_memory;
        int id = vocab_lookup(vocab, str);
        if (id < 0) id = vocab_add(vocab, str);
        free(str);
        if (id < 0 || merges_add(merges, best.left, best.right, id) < 0) goto out_of_memory;
        if (merge_words(words, counts.count, &pairs, best, id) < 0) goto out_of_memory;
    }
    rc = 0;
    goto done;

out_of_memory:
    set_error(err, "out of memory");
done:
    if (words)
        for (int i = 0; i < counts.count; i++) free(words[i].ids);
    free(words);
    pairs_free(&pairs);
    counts_free(&counts);
    return rc;
}
