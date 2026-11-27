#ifndef EXPERIMENT_H
#define EXPERIMENT_H

#include <stdio.h>
#include "channel.h"
#include "scheme.h"

/* Sends `trials` random messages of `datalen` bits through the channel and counts the
   corrupted frames the receiver accepted. Returns the undetected count, or -1 on invalid
   parameters. */
long experiment_run(const Scheme *s, int datalen, long trials, const ErrorModel *m);

/* Detection-rate table for the preset schemes against the preset error models.
   Returns 0 on success. */
int experiment_compare(FILE *out, int datalen, long trials, int csv);

#endif
