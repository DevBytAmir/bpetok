#include "merges.h"
#include <stdlib.h>
#include <string.h>

#define INDEX_INIT_CAP 1024

static unsigned int pair_hash(int left, int right, int cap) {
    unsigned int h = (unsigned int)left * 2654435761u ^ (unsigned int)right * 2246822519u;
    return h % (unsigned int)cap;
}

static void index_put(int *index, int cap, const MergeRule *rules, int rank) {
    unsigned int h = pair_hash(rules[rank].left, rules[rank].right, cap);
    while (index[h] >= 0) h = (h + 1) % (unsigned int)cap;
    index[h] = rank;
}

static int index_grow(MergeList *m) {
    int cap = m->index_cap * 2;
    int *index = malloc((size_t)cap * sizeof(int));
    if (!index) return -1;
    memset(index, -1, (size_t)cap * sizeof(int));
    for (int r = 0; r < m->count; r++) index_put(index, cap, m->rules, r);
    free(m->index);
    m->index     = index;
    m->index_cap = cap;
    return 0;
}

int merges_init(MergeList *m) {
    memset(m, 0, sizeof(*m));
    m->index = malloc(INDEX_INIT_CAP * sizeof(int));
    if (!m->index) return -1;
    memset(m->index, -1, INDEX_INIT_CAP * sizeof(int));
    m->index_cap = INDEX_INIT_CAP;
    return 0;
}

void merges_free(MergeList *m) {
    free(m->rules);
    free(m->index);
    memset(m, 0, sizeof(*m));
}

/* A pair that already has a rule keeps its first (lower) rank. */
int merges_add(MergeList *m, int left, int right, int result) {
    if (merges_rank(m, left, right) >= 0) return 0;
    if (m->count == m->cap) {
        int cap = m->cap ? m->cap * 2 : 256;
        MergeRule *rules = realloc(m->rules, (size_t)cap * sizeof(MergeRule));
        if (!rules) return -1;
        m->rules = rules;
        m->cap   = cap;
    }
    if ((m->count + 1) * 2 > m->index_cap && index_grow(m) < 0) return -1;
    m->rules[m->count] = (MergeRule){ left, right, result };
    index_put(m->index, m->index_cap, m->rules, m->count);
    m->count++;
    return 0;
}

int merges_rank(const MergeList *m, int left, int right) {
    if (!m->index_cap) return -1;
    unsigned int h = pair_hash(left, right, m->index_cap);
    while (m->index[h] >= 0) {
        const MergeRule *r = &m->rules[m->index[h]];
        if (r->left == left && r->right == right) return m->index[h];
        h = (h + 1) % (unsigned int)m->index_cap;
    }
    return -1;
}
