#ifndef PARITY_H
#define PARITY_H

#include <stddef.h>
#include <stdio.h>

/* ----- single parity bit ----- */
int  parity_bit(const char *data, int even);               /* the bit to append */
void parity_encode(const char *data, int even, char *frame);
int  parity_check(const char *frame, int even);            /* 1 = passes */

/* ----- two-dimensional (row + column) parity, even parity only -----
   Frame layout is row-major: each data row followed by its parity bit,
   then a final row holding the column parities and the corner bit. */
typedef struct {
    int valid;        /* frame shape is consistent with cols */
    int ok;           /* every row and column has even parity */
    int bad_rows, bad_cols;
    int correctable;  /* exactly one bad row and one bad column */
    int row, col;     /* 0-based location of the suspected bit */
} P2DResult;

int       parity2d_encode(const char *data, int cols, char *frame, size_t cap); /* frame length or -1 */
P2DResult parity2d_check(const char *frame, int cols);
void      parity2d_print(FILE *f, const char *frame, int cols);

#endif
