#include "experiment.h"
#include "bits.h"

#include <stdlib.h>
#include <string.h>

long experiment_run(const Scheme *s, int datalen, long trials, const ErrorModel *m) {
    char data[MAX_DATA_BITS + 1], frame[MAX_FRAME_BITS + 1];
    long undetected = 0;

    if (datalen < 1 || datalen > MAX_DATA_BITS || trials < 1) return -1;
    for (long t = 0; t < trials; t++) {
        for (int i = 0; i < datalen; i++) data[i] = (char)('0' + ((rand() >> 12) & 1));
        data[datalen] = '\0';

        if (scheme_encode(s, data, frame, sizeof frame) < 0) return -1;
        int flips = channel_apply(frame, m, NULL);
        if (flips < 0) return -1;
        if (flips > 0 && scheme_check(s, frame)) undetected++;   /* corrupted but accepted */
    }
    return undetected;
}

typedef struct { const char *label; ErrorModel model; } Column;

int experiment_compare(FILE *out, int datalen, long trials, int csv) {
    Scheme schemes[6];
    int ns = 0;

    scheme_parity(&schemes[ns++], 1);
    scheme_parity2d(&schemes[ns++], 8);
    scheme_crc(&schemes[ns++], "10011", "CRC-4  (x^4+x+1)");
    scheme_crc(&schemes[ns++], "100000111", "CRC-8  (0x07)");
    scheme_crc(&schemes[ns++], "10001000000100001", "CRC-16 (CCITT)");
    scheme_crc(&schemes[ns++], "100000100110000010001110110110111", "CRC-32 (IEEE)");
    strcpy(schemes[0].name, "Even parity");
    snprintf(schemes[1].name, sizeof schemes[1].name, "2D parity (8 col)");

    Column cols[] = {
        {"1 bit",    {ERR_RANDOM, 1, {0}}},
        {"2 bits",   {ERR_RANDOM, 2, {0}}},
        {"3 bits",   {ERR_RANDOM, 3, {0}}},
        {"5 bits",   {ERR_RANDOM, 5, {0}}},
        {"burst 4",  {ERR_BURST, 4, {0}}},
        {"burst 8",  {ERR_BURST, 8, {0}}},
        {"burst 16", {ERR_BURST, 16, {0}}},
        {"burst 32", {ERR_BURST, 32, {0}}},
    };
    int nc = (int)(sizeof cols / sizeof cols[0]);

    if (csv) {
        fprintf(out, "Scheme");
        for (int c = 0; c < nc; c++) fprintf(out, ",%s", cols[c].label);
        fputc('\n', out);
    } else {
        fprintf(out, "\nDetection rate (%%) - %ld trials per cell, %d data bits per message\n\n", trials, datalen);
        fprintf(out, "%-22s", "Scheme");
        for (int c = 0; c < nc; c++) fprintf(out, " %9s", cols[c].label);
        fputc('\n', out);
    }

    for (int s = 0; s < ns; s++) {
        if (csv) fprintf(out, "%s", schemes[s].name);
        else fprintf(out, "%-22s", schemes[s].name);
        for (int c = 0; c < nc; c++) {
            long undetected = experiment_run(&schemes[s], datalen, trials, &cols[c].model);
            if (undetected < 0) return -1;
            double rate = 100.0 * (double)(trials - undetected) / (double)trials;
            if (csv) fprintf(out, ",%.4f", rate);
            else fprintf(out, " %9.4f", rate);
        }
        fputc('\n', out);
    }
    return 0;
}
