#include "channel.h"
#include "bits.h"

#include <stdlib.h>
#include <string.h>

static int rbit(void) { return (rand() >> 12) & 1; }

int channel_apply(char *frame, const ErrorModel *m, char *mask) {
    int flen = (int)strlen(frame);
    char flipped[MAX_FRAME_BITS + 1];
    int count = 0;

    memset(flipped, 0, sizeof flipped);
    if (flen > MAX_FRAME_BITS) return -1;

    switch (m->kind) {
    case ERR_NONE:
        break;
    case ERR_POSITIONS:
        for (int i = 0; i < m->n; i++) {
            int p = m->positions[i];
            if (p < 0 || p >= flen || flipped[p]) return -1;
            flipped[p] = 1;
        }
        break;
    case ERR_RANDOM:
        if (m->n < 1 || m->n > flen) return -1;
        for (int k = 0; k < m->n; k++) {            /* distinct random positions */
            int p;
            do { p = rand() % flen; } while (flipped[p]);
            flipped[p] = 1;
        }
        break;
    case ERR_BURST: {
        int L = m->n;
        if (L < 1 || L > flen) return -1;
        int start = rand() % (flen - L + 1);
        flipped[start] = 1;                         /* a burst begins and ends with an error */
        flipped[start + L - 1] = 1;
        for (int i = start + 1; i < start + L - 1; i++)
            flipped[i] = (char)rbit();              /* bits in between may or may not flip */
        break;
    }
    }

    for (int i = 0; i < flen; i++) {
        if (flipped[i]) { flip_bit(frame, i); count++; }
        if (mask) mask[i] = flipped[i] ? '^' : ' ';
    }
    if (mask) mask[flen] = '\0';
    return count;
}
