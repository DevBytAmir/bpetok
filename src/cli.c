#include "bpetok.h"
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef _WIN32
#include <fcntl.h>
#include <io.h>
#endif

static const char *USAGE =
    "usage:\n"
    "  bpetok train   <file|dir> --vocab-size <n|small|gpt2|large> --output <file.bpe>\n"
    "  bpetok encode  (<file> | - | --text <string>) --vocab <file.bpe> [--output <file>]\n"
    "  bpetok decode  (<file> | -) --vocab <file.bpe> [--output <file>]\n"
    "  bpetok import  (--gpt2 <vocab.json> <merges.txt> | --hf <tokenizer.json>) --output <file.bpe>\n"
    "  bpetok inspect <file.bpe> [--last <n>]\n"
    "  bpetok --version\n"
    "\n"
    "vocab-size presets: small = 8192, gpt2 = 50257, large = 65536\n";

typedef struct {
    const char *input;
    const char *text;
    const char *vocab;
    const char *output;
    const char *vocab_size;
    const char *gpt2_vocab;
    const char *gpt2_merges;
    const char *hf;
    int         last;
} Args;

static int usage_error(const char *msg) {
    if (msg) fprintf(stderr, "bpetok: %s\n\n", msg);
    fputs(USAGE, stderr);
    return 2;
}

static int parse_args(int argc, char **argv, Args *a) {
    memset(a, 0, sizeof(*a));
    a->last = 20;
    for (int i = 2; i < argc; i++) {
        const char *arg = argv[i];
        int has_value = i + 1 < argc;
        if (strcmp(arg, "--text") == 0 && has_value)            a->text = argv[++i];
        else if (strcmp(arg, "--vocab") == 0 && has_value)      a->vocab = argv[++i];
        else if (strcmp(arg, "--output") == 0 && has_value)     a->output = argv[++i];
        else if (strcmp(arg, "--vocab-size") == 0 && has_value) a->vocab_size = argv[++i];
        else if (strcmp(arg, "--hf") == 0 && has_value)         a->hf = argv[++i];
        else if (strcmp(arg, "--last") == 0 && has_value)       a->last = atoi(argv[++i]);
        else if (strcmp(arg, "--gpt2") == 0 && i + 2 < argc) {
            a->gpt2_vocab  = argv[++i];
            a->gpt2_merges = argv[++i];
        } else if ((arg[0] != '-' || strcmp(arg, "-") == 0) && !a->input) {
            a->input = arg;
        } else {
            fprintf(stderr, "bpetok: unexpected argument '%s'\n\n", arg);
            return -1;
        }
    }
    return 0;
}

static char *read_input(const char *path) {
    FILE *f = strcmp(path, "-") == 0 ? stdin : fopen(path, "rb");
    if (!f) return NULL;
    size_t len = 0, cap = 4096;
    char  *buf = malloc(cap);
    size_t n;
    while (buf && (n = fread(buf + len, 1, cap - len - 1, f)) > 0) {
        len += n;
        if (cap - len - 1 == 0) {
            char *grown = realloc(buf, cap * 2);
            if (!grown) { free(buf); buf = NULL; break; }
            buf = grown;
            cap *= 2;
        }
    }
    if (f != stdin) fclose(f);
    if (buf) buf[len] = '\0';
    return buf;
}

static FILE *open_output(const char *path) {
    if (!path) return stdout;
    FILE *f = fopen(path, "wb");
    if (!f) fprintf(stderr, "bpetok: cannot write %s: %s\n", path, strerror(errno));
    return f;
}

static int close_output(FILE *f) {
    if (f == stdout) return fflush(f) == 0 ? 0 : 1;
    return fclose(f) == 0 ? 0 : 1;
}

static BpeTok *load_vocab(const char *path) {
    BpeTok *tok = bpetok_create();
    if (!tok) { fprintf(stderr, "bpetok: out of memory\n"); return NULL; }
    if (bpetok_load(tok, path) < 0) {
        fprintf(stderr, "bpetok: %s\n", bpetok_error(tok));
        bpetok_free(tok);
        return NULL;
    }
    return tok;
}

static int parse_vocab_size(const char *s) {
    if (strcmp(s, "small") == 0) return 8192;
    if (strcmp(s, "gpt2") == 0) return 50257;
    if (strcmp(s, "large") == 0) return 65536;
    char *end;
    long n = strtol(s, &end, 10);
    return (*s && !*end && n >= 256 && n <= 1 << 24) ? (int)n : -1;
}

static int cmd_train(const Args *a) {
    if (!a->input || !a->vocab_size || !a->output) return usage_error("train needs an input, --vocab-size and --output");
    int size = parse_vocab_size(a->vocab_size);
    if (size < 0) return usage_error("--vocab-size must be a preset or a number of at least 256");

    BpeTok *tok = bpetok_create();
    if (!tok) { fprintf(stderr, "bpetok: out of memory\n"); return 1; }
    int rc = 0;
    if (bpetok_train(tok, a->input, size) < 0 || bpetok_save(tok, a->output) < 0) {
        fprintf(stderr, "bpetok: %s\n", bpetok_error(tok));
        rc = 1;
    } else {
        fprintf(stderr, "trained %d tokens (%d merges), saved to %s\n",
                bpetok_vocab_size(tok), bpetok_merge_count(tok), a->output);
    }
    bpetok_free(tok);
    return rc;
}

static int cmd_encode(const Args *a) {
    if ((!a->input) == (!a->text) || !a->vocab) return usage_error("encode needs one input (a file, - or --text) and --vocab");
    char *text = a->text ? strdup(a->text) : read_input(a->input);
    if (!text) { fprintf(stderr, "bpetok: cannot read %s\n", a->input ? a->input : "text"); return 1; }

    int rc = 1;
    BpeTok *tok = load_vocab(a->vocab);
    size_t  n;
    int    *ids = tok ? bpetok_encode(tok, text, &n) : NULL;
    if (tok && !ids) fprintf(stderr, "bpetok: %s\n", bpetok_error(tok));
    FILE *out = ids ? open_output(a->output) : NULL;
    if (out) {
        for (size_t i = 0; i < n; i++) fprintf(out, i + 1 < n ? "%d " : "%d", ids[i]);
        fputc('\n', out);
        rc = close_output(out);
    }
    bpetok_free_tokens(ids);
    bpetok_free(tok);
    free(text);
    return rc;
}

static int cmd_decode(const Args *a) {
    if (!a->input || !a->vocab) return usage_error("decode needs an input (a file or -) and --vocab");
    char *raw = read_input(a->input);
    if (!raw) { fprintf(stderr, "bpetok: cannot read %s\n", a->input); return 1; }

    size_t n = 0, cap = 256;
    int   *ids = malloc(cap * sizeof(int));
    char  *p = raw, *end;
    int    rc = 1;
    while (ids) {
        long id = strtol(p, &end, 10);
        if (end == p) break;
        if (n == cap) {
            int *grown = realloc(ids, (cap *= 2) * sizeof(int));
            if (!grown) { free(ids); ids = NULL; break; }
            ids = grown;
        }
        ids[n++] = (int)id;
        p = end;
    }
    while (ids && (*p == ' ' || *p == '\n' || *p == '\r' || *p == '\t')) p++;
    if (!ids) fprintf(stderr, "bpetok: out of memory\n");
    else if (*p) fprintf(stderr, "bpetok: input must be token ids separated by whitespace\n");
    else {
        BpeTok *tok  = load_vocab(a->vocab);
        char   *text = tok ? bpetok_decode(tok, ids, n) : NULL;
        if (tok && !text) fprintf(stderr, "bpetok: %s\n", bpetok_error(tok));
        FILE *out = text ? open_output(a->output) : NULL;
        if (out) {
            fputs(text, out);
            rc = close_output(out);
        }
        bpetok_free_string(text);
        bpetok_free(tok);
    }
    free(ids);
    free(raw);
    return rc;
}

static int cmd_import(const Args *a) {
    if ((!a->gpt2_vocab) == (!a->hf) || !a->output) return usage_error("import needs --gpt2 or --hf, and --output");
    BpeTok *tok = bpetok_create();
    if (!tok) { fprintf(stderr, "bpetok: out of memory\n"); return 1; }
    int ok = a->hf ? bpetok_import_hf(tok, a->hf) : bpetok_import_gpt2(tok, a->gpt2_vocab, a->gpt2_merges);
    int rc = 0;
    if (ok < 0 || bpetok_save(tok, a->output) < 0) {
        fprintf(stderr, "bpetok: %s\n", bpetok_error(tok));
        rc = 1;
    } else {
        fprintf(stderr, "imported %d tokens (%d merges), saved to %s\n",
                bpetok_vocab_size(tok), bpetok_merge_count(tok), a->output);
    }
    bpetok_free(tok);
    return rc;
}

static void print_escaped(const char *s) {
    for (const unsigned char *p = (const unsigned char *)s; *p; p++) {
        if (*p == '\n') fputs("\\n", stdout);
        else if (*p == '\t') fputs("\\t", stdout);
        else if (*p == '\\') fputs("\\\\", stdout);
        else if (*p < 0x20 || *p == 0x7f) printf("\\x%02x", *p);
        else putchar(*p);
    }
}

static int cmd_inspect(const Args *a) {
    if (!a->input) return usage_error("inspect needs a vocabulary file");
    BpeTok *tok = load_vocab(a->input);
    if (!tok) return 1;
    int size = bpetok_vocab_size(tok);
    printf("file    %s\ntokens  %d\nmerges  %d\n", a->input, size, bpetok_merge_count(tok));
    int first = size - a->last > 0 ? size - a->last : 0;
    if (first < size) printf("\nlast %d tokens:\n", size - first);
    for (int id = first; id < size; id++) {
        char *text = bpetok_decode(tok, &id, 1);
        printf("  %7d  \"", id);
        print_escaped(text ? text : "");
        printf("\"\n");
        bpetok_free_string(text);
    }
    bpetok_free(tok);
    return 0;
}

int main(int argc, char **argv) {
#ifdef _WIN32
    /* Keep Windows from turning \n into \r\n, so decoded text is the exact input bytes. */
    _setmode(_fileno(stdin), _O_BINARY);
    _setmode(_fileno(stdout), _O_BINARY);
#endif
    if (argc < 2) return usage_error(NULL);
    const char *cmd = argv[1];
    if (strcmp(cmd, "--version") == 0) { printf("bpetok %s\n", bpetok_version()); return 0; }
    if (strcmp(cmd, "--help") == 0 || strcmp(cmd, "-h") == 0) { fputs(USAGE, stdout); return 0; }

    Args a;
    if (parse_args(argc, argv, &a) < 0) return usage_error(NULL);
    if (strcmp(cmd, "train") == 0)   return cmd_train(&a);
    if (strcmp(cmd, "encode") == 0)  return cmd_encode(&a);
    if (strcmp(cmd, "decode") == 0)  return cmd_decode(&a);
    if (strcmp(cmd, "import") == 0)  return cmd_import(&a);
    if (strcmp(cmd, "inspect") == 0) return cmd_inspect(&a);
    fprintf(stderr, "bpetok: unknown command '%s'\n\n", cmd);
    return usage_error(NULL);
}
