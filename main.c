/*
 * Error Detection Simulator
 * Parity (single and 2D) and CRC, worked step by step like on paper, plus a
 * noisy-channel simulator and Monte Carlo detection-rate experiments.
 */
#include <ctype.h>
#include <errno.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "bits.h"
#include "channel.h"
#include "crc.h"
#include "experiment.h"
#include "parity.h"
#include "scheme.h"

#define MAX_TRIALS 200000

/* ---------- input helpers ---------- */

static int read_line(const char *prompt, char *buf, size_t size) {
    printf("%s", prompt);
    fflush(stdout);
    if (!fgets(buf, (int)size, stdin)) return 0;
    size_t len = strlen(buf);
    if (len > 0 && buf[len - 1] == '\n') buf[--len] = '\0';
    else { int c; while ((c = getchar()) != '\n' && c != EOF) {} }
    while (len > 0 && isspace((unsigned char)buf[len - 1])) buf[--len] = '\0';
    char *p = buf;
    while (isspace((unsigned char)*p)) p++;
    if (p != buf) memmove(buf, p, strlen(p) + 1);
    return 1;
}

static int read_int(const char *prompt, long lo, long hi, long *out) {
    char buf[64];
    for (;;) {
        if (!read_line(prompt, buf, sizeof buf)) return 0;
        char *end;
        errno = 0;
        long v = strtol(buf, &end, 10);
        if (buf[0] && *end == '\0' && errno == 0 && v >= lo && v <= hi) { *out = v; return 1; }
        printf("  Please enter a whole number between %ld and %ld.\n", lo, hi);
    }
}

/* returns 1 = got bits, 2 = empty line (only if allow_empty), 0 = end of input */
static int read_bits(const char *prompt, size_t maxlen, char *out, int allow_empty) {
    char buf[MAX_FRAME_BITS + 64];
    for (;;) {
        if (!read_line(prompt, buf, sizeof buf)) return 0;
        strip_spaces(buf);
        if (buf[0] == '\0' && allow_empty) return 2;
        if (is_bitstring(buf) && strlen(buf) <= maxlen) {
            strcpy(out, buf);
            return 1;
        }
        printf("  Enter only 0s and 1s (at most %zu bits).\n", maxlen);
    }
}

static int read_yes(const char *prompt, int default_yes) {
    char buf[16];
    if (!read_line(prompt, buf, sizeof buf)) return default_yes;
    if (buf[0] == '\0') return default_yes;
    return tolower((unsigned char)buf[0]) == 'y';
}

static int read_generator(char *gen) {
    for (;;) {
        int r = read_bits("Generator bits (e.g. 10011): ", MAX_GEN_BITS, gen, 0);
        if (r != 1) return 0;
        if (crc_valid_generator(gen)) {
            char poly[160];
            crc_poly_str(gen, poly, sizeof poly);
            printf("  Generator polynomial: %s  (degree %d)\n", poly, (int)strlen(gen) - 1);
            if (gen[strlen(gen) - 1] == '0') puts("  Note: no x^0 term, which is unusual for a CRC generator.");
            return 1;
        }
        puts("  A generator needs at least 2 bits and must start with 1.");
    }
}

/* ---------- parity ---------- */

static void do_parity(void) {
    char data[MAX_DATA_BITS + 1], frame[MAX_FRAME_BITS + 1], recv[MAX_FRAME_BITS + 1];
    long kind;

    if (read_bits("Data bits: ", MAX_DATA_BITS, data, 0) != 1) return;
    if (!read_int("Parity type: 1) even  2) odd : ", 1, 2, &kind)) return;
    int even = (kind == 1);

    int ones = count_ones(data);
    parity_encode(data, even, frame);
    printf("\nNumber of 1s in data: %d\n", ones);
    printf("Parity bit (%s):    %c   (makes the total number of 1s %s)\n", even ? "even" : "odd", frame[strlen(data)],
           even ? "even" : "odd");
    printf("Transmitted frame:    %s\n", frame);

    int r = read_bits("\nReceived frame to verify (Enter to skip): ", MAX_FRAME_BITS, recv, 1);
    if (r != 1) return;
    printf("Number of 1s in received frame: %d\n", count_ones(recv));
    if (parity_check(recv, even))
        puts("Result: parity OK - no error detected (an even number of flipped bits would also pass).");
    else
        puts("Result: PARITY ERROR - an odd number of bits were flipped.");
}

static void report_2d(const char *frame, int cols, const char *original) {
    P2DResult res = parity2d_check(frame, cols);
    if (!res.valid) { puts("Frame length does not match the matrix shape."); return; }
    printf("Rows with a parity error: %d   Columns with a parity error: %d\n", res.bad_rows, res.bad_cols);
    if (res.ok) {
        puts("Result: all rows and columns OK - no error detected.");
    } else if (res.correctable) {
        char fixed[MAX_FRAME_BITS + 1];
        strcpy(fixed, frame);
        flip_bit(fixed, res.row * (cols + 1) + res.col);
        printf("Result: single-bit error located at row %d, column %d - corrected.\n", res.row + 1, res.col + 1);
        printf("Corrected frame: %s\n", fixed);
        if (original && strcmp(fixed, original) != 0)
            puts("WARNING: this was a miscorrection - more than one bit was actually in error.");
    } else {
        puts("Result: ERROR DETECTED but it cannot be located (more than one bit is in error).");
    }
}

static void do_parity2d(void) {
    char data[MAX_DATA_BITS + 1], frame[MAX_FRAME_BITS + 1], recv[MAX_FRAME_BITS + 1];
    long cols;

    if (read_bits("Data bits: ", MAX_DATA_BITS, data, 0) != 1) return;
    if (!read_int("Bits per row (columns): ", 1, 64, &cols)) return;

    int flen = parity2d_encode(data, (int)cols, frame, sizeof frame);
    if (flen < 0) {
        printf("The data length (%zu) must be a multiple of the number of columns (%ld).\n", strlen(data), cols);
        return;
    }
    printf("\n2D parity matrix (even parity):\n");
    parity2d_print(stdout, frame, (int)cols);
    printf("\nTransmitted frame (row by row): %s\n", frame);

    int r = read_bits("\nReceived frame to verify (Enter to skip): ", MAX_FRAME_BITS, recv, 1);
    if (r != 1) return;
    printf("\nReceived matrix:\n");
    parity2d_print(stdout, recv, (int)cols);
    report_2d(recv, (int)cols, NULL);
}

/* ---------- CRC ---------- */

static void do_crc(void) {
    char data[MAX_DATA_BITS + 1], gen[MAX_GEN_BITS + 1], frame[MAX_FRAME_BITS + 1];
    char recv[MAX_FRAME_BITS + 1], rem[MAX_GEN_BITS + 1];

    if (read_bits("Data bits: ", MAX_DATA_BITS, data, 0) != 1) return;
    if (!read_generator(gen)) return;
    int steps = read_yes("Show the division steps? (Y/n): ", 1);

    int r = (int)strlen(gen) - 1;
    printf("\nAppend %d zeros: %s %.*s\n\n", r, data, r, "0000000000000000000000000000000000");
    int flen = crc_encode(data, gen, frame, rem, steps ? stdout : NULL);
    if (flen < 0) { puts("Message too long."); return; }
    if (!steps) printf("Remainder = %s\n", rem);
    printf("\nCRC (remainder):   %s\n", rem);
    printf("Transmitted frame: %s %s   (data + CRC)\n", data, rem);

    int rr = read_bits("\nReceived frame to verify (Enter to skip): ", MAX_FRAME_BITS, recv, 1);
    if (rr != 1) return;
    puts("\nReceiver divides the whole received frame by the generator:\n");
    int ok = crc_check(recv, gen, rem, steps ? stdout : NULL);
    if (ok < 0) { puts("Received frame is shorter than the generator."); return; }
    if (!steps) printf("Remainder = %s\n", rem);
    puts(ok ? "\nResult: remainder is zero - no error detected."
            : "\nResult: remainder is NOT zero - ERROR DETECTED.");
}

/* ---------- schemes and error models ---------- */

static int choose_scheme(Scheme *s) {
    long c, cols;
    char gen[MAX_GEN_BITS + 1];

    puts("Scheme:  1) Even parity   2) Odd parity   3) 2D parity   4) CRC (your generator)   5) CRC-16-CCITT");
    if (!read_int("Choice: ", 1, 5, &c)) return 0;
    switch (c) {
    case 1: scheme_parity(s, 1); break;
    case 2: scheme_parity(s, 0); break;
    case 3:
        if (!read_int("Bits per row (columns): ", 1, 64, &cols)) return 0;
        scheme_parity2d(s, (int)cols);
        break;
    case 4:
        if (!read_generator(gen)) return 0;
        scheme_crc(s, gen, NULL);
        break;
    default:
        scheme_crc(s, "10001000000100001", "CRC-16 (CCITT)");
        break;
    }
    return 1;
}

static int parse_positions(const char *line, int flen, ErrorModel *m) {
    const char *p = line;
    m->n = 0;
    while (*p) {
        char *end;
        long v = strtol(p, &end, 10);
        if (end == p) return 0;
        if (v < 1 || v > flen || m->n >= 64) return 0;
        m->positions[m->n++] = (int)v - 1;
        p = end;
        while (*p == ' ' || *p == ',') p++;
    }
    return m->n > 0;
}

/* experiment == 1: only random-bits and burst models are offered */
static int choose_error(ErrorModel *m, int experiment, int flen) {
    long c, n;
    memset(m, 0, sizeof *m);

    if (experiment) {
        if (!read_int("Error type:  1) N random bit flips   2) burst error\nChoice: ", 1, 2, &c)) return 0;
        m->kind = (c == 1) ? ERR_RANDOM : ERR_BURST;
    } else {
        if (!read_int("Error type:  1) none   2) specific bit positions   3) N random bit flips   4) burst error\nChoice: ",
                      1, 4, &c))
            return 0;
        m->kind = (c == 1) ? ERR_NONE : (c == 2) ? ERR_POSITIONS : (c == 3) ? ERR_RANDOM : ERR_BURST;
    }

    if (m->kind == ERR_RANDOM) {
        if (!read_int("Number of bits to flip: ", 1, MAX_FRAME_BITS, &n)) return 0;
        m->n = (int)n;
    } else if (m->kind == ERR_BURST) {
        if (!read_int("Burst length (first and last bit are in error): ", 1, MAX_FRAME_BITS, &n)) return 0;
        m->n = (int)n;
    } else if (m->kind == ERR_POSITIONS) {
        char line[256];
        for (;;) {
            if (!read_line("Bit positions to flip, 1 = leftmost (e.g. 3 7): ", line, sizeof line)) return 0;
            if (parse_positions(line, flen, m)) break;
            printf("  Enter up to 64 positions between 1 and %d.\n", flen);
        }
    }
    return 1;
}

/* ---------- noisy channel ---------- */

static void do_channel(void) {
    Scheme s;
    char data[MAX_DATA_BITS + 1], frame[MAX_FRAME_BITS + 1], recv[MAX_FRAME_BITS + 1];
    char mask[MAX_FRAME_BITS + 1], rem[MAX_GEN_BITS + 1];

    if (!choose_scheme(&s)) return;
    if (read_bits("Data bits: ", MAX_DATA_BITS, data, 0) != 1) return;
    int flen = scheme_encode(&s, data, frame, sizeof frame);
    if (flen < 0) { puts("Cannot encode this data with that scheme (check the length / columns)."); return; }

    printf("\nScheme:         %s\n", s.name);
    printf("Sent frame:     %s   (%d bits)\n", frame, flen);

    ErrorModel m;
    if (!choose_error(&m, 0, flen)) return;
    strcpy(recv, frame);
    int flips = channel_apply(recv, &m, mask);
    if (flips < 0) { puts("That error does not fit this frame."); return; }

    printf("\nReceived frame: %s\n", recv);
    printf("Bits flipped:   %s   (%d)\n\n", mask, flips);

    if (s.type == SCH_PARITY) printf("Receiver counts %d ones.\n", count_ones(recv));
    if (s.type == SCH_CRC) {
        crc_check(recv, s.gen, rem, NULL);
        printf("Receiver's remainder: %s\n", rem);
    }
    if (s.type == SCH_PARITY2D) {
        printf("Received matrix:\n");
        parity2d_print(stdout, recv, s.cols);
        report_2d(recv, s.cols, frame);
        puts("");
    }

    int pass = scheme_check(&s, recv);
    if (flips == 0)
        puts("No errors were injected; the frame is accepted.");
    else if (!pass)
        puts("ERROR DETECTED: the receiver rejects the frame (and would ask for retransmission).");
    else
        puts("UNDETECTED ERROR! The frame is corrupted but passes the check.");
}

/* ---------- experiments ---------- */

static void describe_expectation(const Scheme *s, const ErrorModel *m) {
    if (s->type == SCH_PARITY && m->kind == ERR_RANDOM)
        puts(m->n % 2 ? "Theory: an odd number of flips always changes the parity, so 100% is expected."
                      : "Theory: an even number of flips never changes the parity, so 0% is expected.");
    if (s->type == SCH_CRC && m->kind == ERR_BURST && s->gen[strlen(s->gen) - 1] == '1') {
        int r = (int)strlen(s->gen) - 1;
        if (m->n <= r)
            printf("Theory: a CRC of degree %d detects every burst of length <= %d, so 100%% is expected.\n", r, r);
        else if (m->n == r + 1)
            printf("Theory: bursts of length %d escape with probability 2^-%d.\n", r + 1, r - 1);
        else
            printf("Theory: longer bursts escape with probability about 2^-%d.\n", r);
    }
}

static void do_experiment(void) {
    Scheme s;
    ErrorModel m;
    long datalen, trials;

    if (!choose_scheme(&s)) return;
    if (!read_int("Data bits per message (1-1024): ", 1, MAX_DATA_BITS, &datalen)) return;
    if (!read_int("Number of trials (1-200000): ", 1, MAX_TRIALS, &trials)) return;
    if (!choose_error(&m, 1, 0)) return;

    long undetected = experiment_run(&s, (int)datalen, trials, &m);
    if (undetected < 0) { puts("Invalid parameters (for 2D parity the data length must be a multiple of the columns)."); return; }

    printf("\nScheme:           %s\n", s.name);
    printf("Message length:   %ld bits\n", datalen);
    printf("Trials:           %ld\n", trials);
    printf("Undetected:       %ld\n", undetected);
    printf("Detection rate:   %.4f%%\n", 100.0 * (double)(trials - undetected) / (double)trials);
    describe_expectation(&s, &m);
}

static void do_compare(void) {
    long datalen, trials;
    if (!read_int("Data bits per message (multiple of 8, 8-1024): ", 8, MAX_DATA_BITS, &datalen)) return;
    if (datalen % 8 != 0) { puts("Please use a multiple of 8 (the 2D parity row is 8 bits wide)."); return; }
    if (!read_int("Trials per cell (1-200000): ", 1, MAX_TRIALS, &trials)) return;

    puts("Running...");
    if (experiment_compare(stdout, (int)datalen, trials, 0) != 0) { puts("Experiment failed."); return; }

    if (read_yes("\nSave this table as CSV? (y/N): ", 0)) {
        char name[128];
        if (!read_line("File name (e.g. results.csv): ", name, sizeof name) || !name[0]) return;
        FILE *f = fopen(name, "w");
        if (!f) { perror("Cannot open file"); return; }
        experiment_compare(f, (int)datalen, trials, 1);
        fclose(f);
        printf("Saved to %s\n", name);
    }
}

/* ---------- standard CRCs ---------- */

static int selftest(void) {
    const uint8_t *v = (const uint8_t *)"123456789";
    uint8_t buf[4096];
    int fail = 0;

    srand(7);
    for (size_t i = 0; i < sizeof buf; i++) buf[i] = (uint8_t)(rand() >> 8);

#define CHECK(name, got, want)                                                              \
    do {                                                                                    \
        int okk = ((unsigned long)(got) == (unsigned long)(want));                          \
        printf("%s %-34s got 0x%lX\n", okk ? "PASS" : "FAIL", name, (unsigned long)(got));  \
        if (!okk) fail = 1;                                                                 \
    } while (0)

    CHECK("CRC-8 (0x07) of \"123456789\"", crc8(v, 9), 0xF4);
    CHECK("CRC-16/CCITT-FALSE of \"123456789\"", crc16_ccitt(v, 9), 0x29B1);
    CHECK("CRC-32 bitwise of \"123456789\"", crc32_bitwise(v, 9), 0xCBF43926u);
    CHECK("CRC-32 table of \"123456789\"", crc32_table(v, 9), 0xCBF43926u);
    CHECK("CRC-32 table == bitwise (4 KB random)", crc32_table(buf, sizeof buf) == crc32_bitwise(buf, sizeof buf), 1);
#undef CHECK
    return fail;
}

static void print_std(const char *text) {
    const uint8_t *d = (const uint8_t *)text;
    size_t n = strlen(text);
    printf("Input:   \"%s\" (%zu bytes)\n", text, n);
    printf("CRC-8:   0x%02X\n", crc8(d, n));
    printf("CRC-16:  0x%04X   (CCITT, poly 0x1021, init 0xFFFF)\n", crc16_ccitt(d, n));
    printf("CRC-32:  0x%08X   (IEEE 802.3, same as Ethernet and zip)\n", crc32_table(d, n));
}

static void do_standard(void) {
    char text[256];
    if (!read_line("Text to checksum (Enter = self-test with standard test vectors): ", text, sizeof text)) return;
    puts("");
    if (text[0] == '\0') selftest();
    else print_std(text);
}

/* ---------- command line ---------- */

static int cli(int argc, char **argv) {
    char frame[MAX_FRAME_BITS + 1], rem[MAX_GEN_BITS + 1];

    if (strcmp(argv[1], "crc") == 0 && argc == 4) {
        if (!is_bitstring(argv[2]) || strlen(argv[2]) > MAX_DATA_BITS || !crc_valid_generator(argv[3])) {
            fprintf(stderr, "Invalid data or generator.\n");
            return 1;
        }
        char poly[160];
        crc_poly_str(argv[3], poly, sizeof poly);
        crc_encode(argv[2], argv[3], frame, rem, NULL);
        printf("Generator:  %s  (%s)\nRemainder:  %s\nFrame:      %s\n", argv[3], poly, rem, frame);
        return 0;
    }
    if (strcmp(argv[1], "crccheck") == 0 && argc == 4) {
        if (!is_bitstring(argv[2]) || !crc_valid_generator(argv[3])) { fprintf(stderr, "Invalid input.\n"); return 1; }
        int ok = crc_check(argv[2], argv[3], rem, NULL);
        if (ok < 0) { fprintf(stderr, "Frame shorter than generator.\n"); return 1; }
        printf("Remainder:  %s\nResult:     %s\n", rem, ok ? "OK" : "ERROR");
        return ok ? 0 : 2;
    }
    if (strcmp(argv[1], "parity") == 0 && argc == 4) {
        int even = strcmp(argv[2], "even") == 0;
        if ((!even && strcmp(argv[2], "odd") != 0) || !is_bitstring(argv[3]) || strlen(argv[3]) > MAX_DATA_BITS) {
            fprintf(stderr, "Usage: %s parity even|odd <bits>\n", argv[0]);
            return 1;
        }
        parity_encode(argv[3], even, frame);
        printf("Parity bit: %c\nFrame:      %s\n", frame[strlen(argv[3])], frame);
        return 0;
    }
    if (strcmp(argv[1], "parity2d") == 0 && argc == 4) {
        int cols = atoi(argv[2]);
        if (!is_bitstring(argv[3]) || parity2d_encode(argv[3], cols, frame, sizeof frame) < 0) {
            fprintf(stderr, "Invalid input (length must be a multiple of columns).\n");
            return 1;
        }
        printf("Frame:      %s\n", frame);
        return 0;
    }
    if (strcmp(argv[1], "std") == 0 && argc == 3) { print_std(argv[2]); return 0; }
    if (strcmp(argv[1], "selftest") == 0) return selftest();
    if (strcmp(argv[1], "compare") == 0 && (argc == 4 || argc == 5)) {
        int datalen = atoi(argv[2]);
        long trials = atol(argv[3]);
        int csv = (argc == 5 && strcmp(argv[4], "--csv") == 0);
        if (datalen < 8 || datalen % 8 != 0 || datalen > MAX_DATA_BITS || trials < 1 || trials > MAX_TRIALS) {
            fprintf(stderr, "datalen: multiple of 8 (8-1024); trials: 1-%d\n", MAX_TRIALS);
            return 1;
        }
        return experiment_compare(stdout, datalen, trials, csv) == 0 ? 0 : 1;
    }

    fprintf(stderr,
            "Usage:\n"
            "  %s                              interactive menu\n"
            "  %s crc <data> <generator>       e.g. crc 1101011011 10011\n"
            "  %s crccheck <frame> <generator>\n"
            "  %s parity even|odd <bits>\n"
            "  %s parity2d <cols> <bits>\n"
            "  %s std <text>                   CRC-8/16/32 of text\n"
            "  %s selftest                     standard CRC test vectors\n"
            "  %s compare <databits> <trials> [--csv]\n"
            "  add  --seed N  as the first argument for reproducible random results\n",
            argv[0], argv[0], argv[0], argv[0], argv[0], argv[0], argv[0], argv[0]);
    return 1;
}

/* ---------- main ---------- */

static void print_menu(void) {
    puts("\n=================================================");
    puts("          ERROR DETECTION SIMULATOR");
    puts("=================================================");
    puts(" 1. Parity bit (even / odd)");
    puts(" 2. 2D parity (row + column)");
    puts(" 3. CRC step by step (modulo-2 division)");
    puts(" 4. Send a frame through a noisy channel");
    puts(" 5. Detection experiment (one scheme, many trials)");
    puts(" 6. Comparison table (all schemes, all error types)");
    puts(" 7. Standard CRC-8 / CRC-16 / CRC-32 of text");
    puts(" 0. Exit");
}

int main(int argc, char **argv) {
    unsigned seed = (unsigned)time(NULL);

    if (argc >= 3 && strcmp(argv[1], "--seed") == 0) {
        seed = (unsigned)strtoul(argv[2], NULL, 10);
        argv += 2;
        argc -= 2;
        argv[0] = "errsim";
    }
    srand(seed);
    if (argc > 1) return cli(argc, argv);

    printf("Random seed: %u  (run './errsim --seed %u' to repeat the same random errors)\n", seed, seed);
    for (;;) {
        print_menu();
        long choice;
        if (!read_int("Choose an option: ", 0, 7, &choice)) break;
        puts("");
        switch (choice) {
        case 0: puts("Goodbye!"); return 0;
        case 1: do_parity(); break;
        case 2: do_parity2d(); break;
        case 3: do_crc(); break;
        case 4: do_channel(); break;
        case 5: do_experiment(); break;
        case 6: do_compare(); break;
        case 7: do_standard(); break;
        }
    }
    return 0;
}
