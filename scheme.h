#ifndef SCHEME_H
#define SCHEME_H

#include <stddef.h>
#include "bits.h"

typedef enum { SCH_PARITY, SCH_PARITY2D, SCH_CRC } SchemeType;

typedef struct {
    SchemeType type;
    int even;                   /* single parity: 1 = even, 0 = odd */
    int cols;                   /* 2D parity: bits per row */
    char gen[MAX_GEN_BITS + 1]; /* CRC generator */
    char name[64];
} Scheme;

void scheme_parity(Scheme *s, int even);
void scheme_parity2d(Scheme *s, int cols);
int  scheme_crc(Scheme *s, const char *gen, const char *label);   /* 0 if the generator is invalid */

int scheme_encode(const Scheme *s, const char *data, char *frame, size_t cap); /* frame length or -1 */
int scheme_check(const Scheme *s, const char *frame);                          /* 1 = frame passes */

#endif
