#include "bits.h"

#include <ctype.h>
#include <string.h>

int is_bitstring(const char *s) {
    if (*s == '\0') return 0;
    for (; *s; s++)
        if (*s != '0' && *s != '1') return 0;
    return 1;
}

int count_ones(const char *s) {
    int n = 0;
    for (; *s; s++) n += (*s == '1');
    return n;
}

void flip_bit(char *s, int idx) {
    s[idx] = (s[idx] == '0') ? '1' : '0';
}

void strip_spaces(char *s) {
    char *w = s;
    for (; *s; s++)
        if (!isspace((unsigned char)*s)) *w++ = *s;
    *w = '\0';
}
