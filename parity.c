#include "parity.h"
#include "bits.h"

#include <string.h>

int parity_bit(const char *data, int even) {
    int odd_ones = count_ones(data) & 1;
    return even ? odd_ones : !odd_ones;     /* make the total even (or odd) */
}

void parity_encode(const char *data, int even, char *frame) {
    size_t n = strlen(data);
    memcpy(frame, data, n);
    frame[n] = (char)('0' + parity_bit(data, even));
    frame[n + 1] = '\0';
}

int parity_check(const char *frame, int even) {
    int odd_ones = count_ones(frame) & 1;
    return even ? odd_ones == 0 : odd_ones == 1;
}

int parity2d_encode(const char *data, int cols, char *frame, size_t cap) {
    int len = (int)strlen(data);
    if (cols < 1 || len == 0 || len % cols != 0) return -1;
    int rows = len / cols, w = cols + 1;
    if ((size_t)((rows + 1) * w) + 1 > cap) return -1;

    for (int r = 0; r < rows; r++) {
        int ones = 0;
        for (int c = 0; c < cols; c++) {
            char b = data[r * cols + c];
            frame[r * w + c] = b;
            ones += (b == '1');
        }
        frame[r * w + cols] = (char)('0' + (ones & 1));          /* row parity */
    }
    int corner = 0;
    for (int c = 0; c < cols; c++) {
        int ones = 0;
        for (int r = 0; r < rows; r++) ones += (data[r * cols + c] == '1');
        frame[rows * w + c] = (char)('0' + (ones & 1));          /* column parity */
        corner ^= (ones & 1);
    }
    frame[rows * w + cols] = (char)('0' + corner);
    frame[(rows + 1) * w] = '\0';
    return (rows + 1) * w;
}

P2DResult parity2d_check(const char *frame, int cols) {
    P2DResult res;
    memset(&res, 0, sizeof res);
    res.row = res.col = -1;

    int flen = (int)strlen(frame), w = cols + 1;
    if (cols < 1 || flen % w != 0 || flen / w < 2) return res;
    int rows = flen / w;
    res.valid = 1;

    int bad_row = -1, bad_col = -1;
    for (int r = 0; r < rows; r++) {
        int ones = 0;
        for (int c = 0; c < w; c++) ones += (frame[r * w + c] == '1');
        if (ones & 1) { res.bad_rows++; bad_row = r; }
    }
    for (int c = 0; c < w; c++) {
        int ones = 0;
        for (int r = 0; r < rows; r++) ones += (frame[r * w + c] == '1');
        if (ones & 1) { res.bad_cols++; bad_col = c; }
    }
    res.ok = (res.bad_rows == 0 && res.bad_cols == 0);
    if (res.bad_rows == 1 && res.bad_cols == 1) {
        res.correctable = 1;
        res.row = bad_row;
        res.col = bad_col;
    }
    return res;
}

void parity2d_print(FILE *f, const char *frame, int cols) {
    int w = cols + 1, rows = (int)strlen(frame) / w;
    for (int r = 0; r < rows; r++) {
        if (r == rows - 1) {
            fputs("   ", f);
            for (int c = 0; c < cols; c++) fputs("--", f);
            fputs("-+--\n", f);
        }
        fputs("   ", f);
        for (int c = 0; c < w; c++) {
            if (c == cols) fputs("| ", f);
            fprintf(f, "%c ", frame[r * w + c]);
        }
        if (r == rows - 1) fputs("  <- column parity", f);
        fputc('\n', f);
    }
    fprintf(f, "   (last column = row parity)\n");
}
