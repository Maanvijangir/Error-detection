#ifndef CHANNEL_H
#define CHANNEL_H

typedef enum { ERR_NONE, ERR_POSITIONS, ERR_RANDOM, ERR_BURST } ErrKind;

typedef struct {
    ErrKind kind;
    int n;                 /* number of bits (ERR_RANDOM/ERR_POSITIONS) or burst length (ERR_BURST) */
    int positions[64];     /* 0-based, for ERR_POSITIONS */
} ErrorModel;

/* Corrupts the frame in place. mask (same length as frame + 1) receives '^' under
   every flipped bit (may be NULL). Returns the number of flipped bits, or -1 if the
   error model does not fit the frame. */
int channel_apply(char *frame, const ErrorModel *m, char *mask);

#endif
