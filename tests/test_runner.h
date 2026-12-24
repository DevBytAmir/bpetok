#pragma once
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

static int tests_run;
static int tests_failed;
static int current_failed;

#define CHECK(cond) do {                                                    \
    if (!(cond)) {                                                          \
        printf("FAIL\n    %s:%d: %s\n", __FILE__, __LINE__, #cond);         \
        current_failed = 1;                                                 \
        return;                                                             \
    }                                                                       \
} while (0)

#define CHECK_INT(a, b)  CHECK((a) == (b))
#define CHECK_STR(a, b)  CHECK((a) != NULL && strcmp((a), (b)) == 0)

#define RUN(fn) do {                                                        \
    printf("  %-48s ", #fn);                                                \
    fflush(stdout);                                                         \
    current_failed = 0;                                                     \
    tests_run++;                                                            \
    fn();                                                                   \
    if (current_failed) tests_failed++;                                     \
    else printf("ok\n");                                                    \
} while (0)

#define DONE() do {                                                         \
    printf("  %d of %d passed\n\n", tests_run - tests_failed, tests_run);  \
    return tests_failed ? 1 : 0;                                            \
} while (0)

/* Writes `contents` to a new temporary file and returns its path (freed by the caller). */
static inline char *temp_file(const char *contents) {
    const char *dir = getenv("TMPDIR");
    if (!dir || !*dir) dir = getenv("TEMP");
    char *path = malloc(4096);
    if (!path) return NULL;
    snprintf(path, 4096, "%s/bpetok-test-XXXXXX", dir && *dir ? dir : "/tmp");
    int fd = mkstemp(path);
    if (fd < 0) { free(path); return NULL; }
    FILE *f = fdopen(fd, "wb");
    if (contents) fputs(contents, f);
    fclose(f);
    return path;
}

static inline void remove_file(char *path) {
    if (path) unlink(path);
    free(path);
}
