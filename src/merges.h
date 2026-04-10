#pragma once

typedef struct {
    int left;
    int right;
    int result;
} MergeRule;

/* Merge rules in the order they were learned; a rule's index is its rank. */
typedef struct {
    MergeRule *rules;
    int        count;
    int        cap;
    int       *index;
    int        index_cap;
} MergeList;

int  merges_init(MergeList *m);
void merges_free(MergeList *m);
int  merges_add(MergeList *m, int left, int right, int result);
int  merges_rank(const MergeList *m, int left, int right);
