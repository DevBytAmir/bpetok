#include "pretok.h"

static int is_space(unsigned char c) {
    return c == ' ' || c == '\t' || c == '\n' || c == '\v' || c == '\f' || c == '\r';
}

static int is_letter(unsigned char c) {
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c >= 0x80;
}

static int is_digit(unsigned char c) {
    return c >= '0' && c <= '9';
}

static int is_other(unsigned char c) {
    return !is_space(c) && !is_letter(c) && !is_digit(c);
}

size_t pretok_piece(const char *text, size_t len) {
    const unsigned char *s = (const unsigned char *)text;
    if (len == 0) return 0;

    if (s[0] == '\'' && len >= 2) {
        if (len >= 3 && ((s[1] == 'r' && s[2] == 'e') || (s[1] == 'v' && s[2] == 'e') ||
                         (s[1] == 'l' && s[2] == 'l')))
            return 3;
        if (s[1] == 's' || s[1] == 't' || s[1] == 'm' || s[1] == 'd') return 2;
    }

    size_t i = (s[0] == ' ' && len > 1) ? 1 : 0;
    int (*same)(unsigned char) = NULL;
    if (is_letter(s[i]))      same = is_letter;
    else if (is_digit(s[i]))  same = is_digit;
    else if (is_other(s[i]))  same = is_other;
    if (same) {
        while (i < len && same(s[i])) i++;
        return i;
    }

    /* A whitespace run leaves its last character to start the next piece,
       so " word" stays together. */
    size_t j = 0;
    while (j < len && is_space(s[j])) j++;
    if (j < len && j > 1) return j - 1;
    return j;
}
