#include "scheme.h"
#include "crc.h"
#include "parity.h"

#include <stdio.h>
#include <string.h>

void scheme_parity(Scheme *s, int even) {
    memset(s, 0, sizeof *s);
    s->type = SCH_PARITY;
    s->even = even;
    snprintf(s->name, sizeof s->name, "%s parity", even ? "Even" : "Odd");
}

void scheme_parity2d(Scheme *s, int cols) {
    memset(s, 0, sizeof *s);
    s->type = SCH_PARITY2D;
    s->cols = cols;
    snprintf(s->name, sizeof s->name, "2D parity (%d col)", cols);
}

int scheme_crc(Scheme *s, const char *gen, const char *label) {
    if (!crc_valid_generator(gen)) return 0;
    memset(s, 0, sizeof *s);
    s->type = SCH_CRC;
    snprintf(s->gen, sizeof s->gen, "%s", gen);
    if (label) snprintf(s->name, sizeof s->name, "%s", label);
    else snprintf(s->name, sizeof s->name, "CRC-%d (%.33s)", (int)strlen(gen) - 1, gen);
    return 1;
}

int scheme_encode(const Scheme *s, const char *data, char *frame, size_t cap) {
    size_t n = strlen(data);
    char rem[MAX_GEN_BITS + 1];

    switch (s->type) {
    case SCH_PARITY:
        if (n + 2 > cap) return -1;
        parity_encode(data, s->even, frame);
        return (int)n + 1;
    case SCH_PARITY2D:
        return parity2d_encode(data, s->cols, frame, cap);
    case SCH_CRC:
        if (n + strlen(s->gen) > cap) return -1;
        return crc_encode(data, s->gen, frame, rem, NULL);
    }
    return -1;
}

int scheme_check(const Scheme *s, const char *frame) {
    char rem[MAX_GEN_BITS + 1];

    switch (s->type) {
    case SCH_PARITY:   return parity_check(frame, s->even);
    case SCH_PARITY2D: return parity2d_check(frame, s->cols).ok;
    case SCH_CRC:      return crc_check(frame, s->gen, rem, NULL) == 1;
    }
    return 0;
}
