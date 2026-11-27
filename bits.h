#ifndef BITS_H
#define BITS_H

#define MAX_DATA_BITS  1024
#define MAX_GEN_BITS   33          /* up to a degree-32 generator polynomial */
#define MAX_FRAME_BITS 2300        /* room for the largest 2D parity frame */

int  is_bitstring(const char *s);  /* non-empty and only '0' / '1' */
int  count_ones(const char *s);
void flip_bit(char *s, int idx);
void strip_spaces(char *s);

#endif
