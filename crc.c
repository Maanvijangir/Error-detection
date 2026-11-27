#include "crc.h"
#include "bits.h"

#include <string.h>

int crc_valid_generator(const char *gen) {
    size_t n = strlen(gen);
    return is_bitstring(gen) && n >= 2 && n <= MAX_GEN_BITS && gen[0] == '1';
}

void crc_poly_str(const char *gen, char *out, size_t cap) {
    int g = (int)strlen(gen);
    size_t len = 0;
    out[0] = '\0';
    for (int i = 0; i < g; i++) {
        if (gen[i] != '1') continue;
        int deg = g - 1 - i;
        const char *sep = len ? " + " : "";
        int n;
        if (deg >= 2) n = snprintf(out + len, cap - len, "%sx^%d", sep, deg);
        else if (deg == 1) n = snprintf(out + len, cap - len, "%sx", sep);
        else n = snprintf(out + len, cap - len, "%s1", sep);
        if (n < 0 || (size_t)n >= cap - len) break;
        len += (size_t)n;
    }
}

/* Prints one line of the working. s == NULL prints a dashed rule. */
static void print_row(FILE *f, const char *s, int start, int len, int total, int split) {
    fputs("  ", f);
    for (int p = 0; p < total; p++) {
        int inside = (p >= start && p < start + len);
        if (p == split) fputc((s == NULL && inside && p > start) ? '-' : ' ', f);
        fputc(inside ? (s ? s[p - start] : '-') : ' ', f);
    }
    fputc('\n', f);
}

void crc_divide(const char *dividend, const char *gen, char *rem, FILE *trace, int split) {
    int n = (int)strlen(dividend), g = (int)strlen(gen);
    char work[MAX_FRAME_BITS + 1];
    memcpy(work, dividend, (size_t)n + 1);

    int steps = 0;
    for (int i = 0; i + g <= n; i++) {
        if (work[i] != '1') continue;           /* leading bit 0: just shift */
        if (trace) {
            fprintf(trace, "Step %d:\n", ++steps);
            print_row(trace, work, 0, n, n, split);
            print_row(trace, gen, i, g, n, split);
            print_row(trace, NULL, i, g, n, split);
        }
        for (int j = 0; j < g; j++)
            work[i + j] = (work[i + j] == gen[j]) ? '0' : '1';   /* XOR */
        if (trace) print_row(trace, work, 0, n, n, split);
    }
    memcpy(rem, work + n - (g - 1), (size_t)(g - 1));
    rem[g - 1] = '\0';
    if (trace) fprintf(trace, "Remainder = %s\n", rem);
}

int crc_encode(const char *data, const char *gen, char *frame, char *rem, FILE *trace) {
    int d = (int)strlen(data), r = (int)strlen(gen) - 1;
    char dividend[MAX_FRAME_BITS + 1];

    if (d + r > MAX_FRAME_BITS) return -1;
    memcpy(dividend, data, (size_t)d);
    memset(dividend + d, '0', (size_t)r);           /* append r zeros */
    dividend[d + r] = '\0';

    crc_divide(dividend, gen, rem, trace, d);
    memcpy(frame, data, (size_t)d);
    memcpy(frame + d, rem, (size_t)r + 1);          /* data followed by the CRC */
    return d + r;
}

int crc_check(const char *frame, const char *gen, char *rem, FILE *trace) {
    if ((int)strlen(frame) < (int)strlen(gen)) return -1;
    crc_divide(frame, gen, rem, trace, -1);
    return count_ones(rem) == 0;                    /* zero remainder = no error detected */
}

/* ---------- standard CRCs ---------- */

uint8_t crc8(const uint8_t *d, size_t n) {
    uint8_t c = 0x00;
    for (size_t i = 0; i < n; i++) {
        c ^= d[i];
        for (int b = 0; b < 8; b++)
            c = (c & 0x80) ? (uint8_t)((c << 1) ^ 0x07) : (uint8_t)(c << 1);
    }
    return c;
}

uint16_t crc16_ccitt(const uint8_t *d, size_t n) {
    uint16_t c = 0xFFFF;
    for (size_t i = 0; i < n; i++) {
        c ^= (uint16_t)((uint16_t)d[i] << 8);
        for (int b = 0; b < 8; b++)
            c = (c & 0x8000) ? (uint16_t)((c << 1) ^ 0x1021) : (uint16_t)(c << 1);
    }
    return c;
}

uint32_t crc32_bitwise(const uint8_t *d, size_t n) {
    uint32_t c = 0xFFFFFFFFu;
    for (size_t i = 0; i < n; i++) {
        c ^= d[i];
        for (int b = 0; b < 8; b++)
            c = (c & 1) ? (c >> 1) ^ 0xEDB88320u : (c >> 1);
    }
    return ~c;
}

static uint32_t crc_table[256];
static int crc_table_ready;

static void crc_table_init(void) {
    for (uint32_t i = 0; i < 256; i++) {
        uint32_t c = i;
        for (int b = 0; b < 8; b++) c = (c & 1) ? (c >> 1) ^ 0xEDB88320u : (c >> 1);
        crc_table[i] = c;
    }
    crc_table_ready = 1;
}

uint32_t crc32_table(const uint8_t *d, size_t n) {
    if (!crc_table_ready) crc_table_init();
    uint32_t c = 0xFFFFFFFFu;
    for (size_t i = 0; i < n; i++) c = crc_table[(c ^ d[i]) & 0xFF] ^ (c >> 8);
    return ~c;
}
