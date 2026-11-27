#ifndef CRC_H
#define CRC_H

#include <stddef.h>
#include <stdint.h>
#include <stdio.h>

/* ----- textbook CRC on bit strings (modulo-2 long division) ----- */
int  crc_valid_generator(const char *gen);        /* length 2..33, starts with '1' */
void crc_poly_str(const char *gen, char *out, size_t cap);   /* "x^4 + x + 1" */

/* Divide `dividend` by `gen`; remainder (len(gen)-1 bits) goes to rem.
   If trace is not NULL every XOR step is printed. `split` marks where the
   appended zeros start (use -1 for none). */
void crc_divide(const char *dividend, const char *gen, char *rem, FILE *trace, int split);

int  crc_encode(const char *data, const char *gen, char *frame, char *rem, FILE *trace);
int  crc_check(const char *frame, const char *gen, char *rem, FILE *trace); /* 1 ok, 0 error, -1 too short */

/* ----- standard CRCs over bytes ----- */
uint8_t  crc8(const uint8_t *d, size_t n);            /* poly 0x07, init 0x00 */
uint16_t crc16_ccitt(const uint8_t *d, size_t n);     /* poly 0x1021, init 0xFFFF */
uint32_t crc32_bitwise(const uint8_t *d, size_t n);   /* IEEE 802.3, reflected */
uint32_t crc32_table(const uint8_t *d, size_t n);     /* same result, table driven */

#endif
