#include "import.h"
#include "cJSON.h"
#include "error.h"
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* GPT-2 shows every byte as a printable character: code point -> byte, or -1. */
static int byte_of_char[324];

static void build_byte_table(void) {
    for (int c = 0; c < 324; c++) byte_of_char[c] = -1;
    int extra = 0;
    for (int b = 0; b < 256; b++) {
        int printable = (b >= '!' && b <= '~') || (b >= 0xA1 && b <= 0xAC) || (b >= 0xAE && b <= 0xFF);
        byte_of_char[printable ? b : 256 + extra++] = b;
    }
}

/* Decodes one UTF-8 character; returns its length, or 0 if the bytes are not valid. */
static int utf8_char(const unsigned char *s, int *cp) {
    if (s[0] < 0x80) { *cp = s[0]; return 1; }
    if ((s[0] & 0xE0) == 0xC0 && (s[1] & 0xC0) == 0x80) {
        *cp = ((s[0] & 0x1F) << 6) | (s[1] & 0x3F);
        return 2;
    }
    return 0;
}

/* GPT-2 token text to "<xx>" form, or NULL if it is not in the byte alphabet. */
static char *bytes_form(const char *token) {
    size_t len = strlen(token);
    char *out = malloc(len * 4 + 1);
    if (!out) return NULL;
    const unsigned char *s = (const unsigned char *)token;
    size_t pos = 0;
    while (*s) {
        int cp, n = utf8_char(s, &cp);
        if (n == 0 || cp >= 324 || byte_of_char[cp] < 0) { free(out); return NULL; }
        pos += (size_t)snprintf(out + pos, 5, "<%02x>", byte_of_char[cp]);
        s += n;
    }
    out[pos] = '\0';
    return out;
}

static char *read_all(const char *path, char *err) {
    FILE *f = fopen(path, "rb");
    if (!f) { set_error(err, "cannot open %s: %s", path, strerror(errno)); return NULL; }
    char  *buf = NULL;
    size_t len = 0, cap = 0, n;
    char   chunk[65536];
    while ((n = fread(chunk, 1, sizeof(chunk), f)) > 0) {
        if (len + n + 1 > cap) {
            cap = (len + n + 1) * 2;
            char *grown = realloc(buf, cap);
            if (!grown) { free(buf); fclose(f); set_error(err, "out of memory"); return NULL; }
            buf = grown;
        }
        memcpy(buf + len, chunk, n);
        len += n;
    }
    fclose(f);
    if (!buf) buf = calloc(1, 1);
    else buf[len] = '\0';
    return buf;
}

/* Adds a {"token": id, ...} object in id order; the ids must run from 0 without gaps. */
static int add_vocab_object(Vocab *vocab, const cJSON *obj, const char *path, char *err) {
    int n = cJSON_GetArraySize(obj);
    const char **by_id = calloc((size_t)n + 1, sizeof(char *));
    if (!by_id) { set_error(err, "out of memory"); return -1; }
    const cJSON *item;
    int rc = -1;
    cJSON_ArrayForEach(item, obj) {
        int id = cJSON_IsNumber(item) ? item->valueint : -1;
        if (id < 0 || id >= n || by_id[id]) {
            set_error(err, "%s: token ids must run from 0 to %d without gaps", path, n - 1);
            goto done;
        }
        by_id[id] = item->string;
    }
    for (int id = 0; id < n; id++) {
        char *s = bytes_form(by_id[id]);
        if (!s) {
            set_error(err, "%s: token %d is not a byte-level token", path, id);
            goto done;
        }
        int added = vocab_add(vocab, s);
        free(s);
        if (added != id) { set_error(err, "%s: token %d appears twice", path, id); goto done; }
    }
    rc = 0;
done:
    free(by_id);
    return rc;
}

static int add_merge(Vocab *vocab, MergeList *merges, const char *left, const char *right,
                     const char *path, int line, char *err) {
    char *l = bytes_form(left);
    char *r = bytes_form(right);
    char *joined = (l && r) ? malloc(strlen(l) + strlen(r) + 1) : NULL;
    int rc = -1;
    if (!joined) {
        set_error(err, "%s: merge %d is not made of byte-level tokens", path, line);
        goto done;
    }
    strcpy(joined, l);
    strcat(joined, r);
    int li = vocab_lookup(vocab, l), ri = vocab_lookup(vocab, r), res = vocab_lookup(vocab, joined);
    if (li < 0 || ri < 0 || res < 0) {
        set_error(err, "%s: merge %d uses a token that is not in the vocabulary", path, line);
        goto done;
    }
    rc = merges_add(merges, li, ri, res);
    if (rc < 0) set_error(err, "out of memory");
done:
    free(l);
    free(r);
    free(joined);
    return rc;
}

int import_gpt2(Vocab *vocab, MergeList *merges, const char *vocab_path,
                const char *merges_path, char *err) {
    build_byte_table();
    char *json = read_all(vocab_path, err);
    if (!json) return -1;
    cJSON *root = cJSON_Parse(json);
    free(json);
    if (!cJSON_IsObject(root)) {
        cJSON_Delete(root);
        set_error(err, "%s is not a JSON object", vocab_path);
        return -1;
    }
    int rc = add_vocab_object(vocab, root, vocab_path, err);
    cJSON_Delete(root);
    if (rc < 0) return -1;

    char *text = read_all(merges_path, err);
    if (!text) return -1;
    int line_no = 0;
    for (char *line = strtok(text, "\n"); line && rc == 0; line = strtok(NULL, "\n")) {
        line_no++;
        line[strcspn(line, "\r")] = '\0';
        if (line[0] == '\0' || strncmp(line, "#version", 8) == 0) continue;
        char *space = strchr(line, ' ');
        if (!space) {
            set_error(err, "%s line %d: expected two tokens", merges_path, line_no);
            rc = -1;
            break;
        }
        *space = '\0';
        rc = add_merge(vocab, merges, line, space + 1, merges_path, line_no, err);
    }
    free(text);
    return rc;
}

static int is_byte_level(const cJSON *pre) {
    const cJSON *type = cJSON_GetObjectItem(pre, "type");
    if (!cJSON_IsString(type)) return 0;
    if (strcmp(type->valuestring, "ByteLevel") == 0) return 1;
    const cJSON *item;
    cJSON_ArrayForEach(item, cJSON_GetObjectItem(pre, "pretokenizers"))
        if (is_byte_level(item)) return 1;
    return 0;
}

int import_hf(Vocab *vocab, MergeList *merges, const char *path, char *err) {
    build_byte_table();
    char *json = read_all(path, err);
    if (!json) return -1;
    cJSON *root = cJSON_Parse(json);
    free(json);
    int rc = -1;
    const cJSON *model = cJSON_GetObjectItem(root, "model");
    const cJSON *type  = cJSON_GetObjectItem(model, "type");
    if (!cJSON_IsString(type) || strcmp(type->valuestring, "BPE") != 0) {
        set_error(err, "%s is not a BPE tokenizer", path);
        goto done;
    }
    if (!is_byte_level(cJSON_GetObjectItem(root, "pre_tokenizer"))) {
        set_error(err, "%s: only byte-level BPE tokenizers are supported", path);
        goto done;
    }
    if (add_vocab_object(vocab, cJSON_GetObjectItem(model, "vocab"), path, err) < 0) goto done;

    int i = 0;
    const cJSON *merge;
    cJSON_ArrayForEach(merge, cJSON_GetObjectItem(model, "merges")) {
        i++;
        char pair[2][4096] = { "", "" };
        if (cJSON_IsString(merge)) {
            if (sscanf(merge->valuestring, "%4095s %4095s", pair[0], pair[1]) != 2) pair[0][0] = '\0';
        } else if (cJSON_GetArraySize(merge) == 2 && cJSON_IsString(cJSON_GetArrayItem(merge, 0)) &&
                   cJSON_IsString(cJSON_GetArrayItem(merge, 1))) {
            snprintf(pair[0], sizeof(pair[0]), "%s", cJSON_GetArrayItem(merge, 0)->valuestring);
            snprintf(pair[1], sizeof(pair[1]), "%s", cJSON_GetArrayItem(merge, 1)->valuestring);
        }
        if (!pair[0][0]) { set_error(err, "%s: merge %d is not a pair of tokens", path, i); goto done; }
        if (add_merge(vocab, merges, pair[0], pair[1], path, i, err) < 0) goto done;
    }

    const cJSON *added;
    cJSON_ArrayForEach(added, cJSON_GetObjectItem(root, "added_tokens")) {
        const cJSON *id      = cJSON_GetObjectItem(added, "id");
        const cJSON *content = cJSON_GetObjectItem(added, "content");
        if (!cJSON_IsNumber(id) || !cJSON_IsString(content)) continue;
        if (id->valueint < vocab->size) continue;
        if (id->valueint > vocab->size || vocab_add(vocab, content->valuestring) != id->valueint) {
            set_error(err, "%s: added token %d does not follow the vocabulary", path, id->valueint);
            goto done;
        }
    }
    rc = 0;
done:
    cJSON_Delete(root);
    return rc;
}
