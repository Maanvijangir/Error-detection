# Error Detection Simulator (C)

Parity and CRC worked step by step, exactly like the numerical problems done on paper, plus a
noisy-channel simulator and Monte Carlo experiments that measure how well each method really
detects errors.

## Features
1. **Parity bit** (even / odd): compute the parity bit and verify a received frame
2. **2D parity** (row + column): show the parity matrix, detect errors, locate and correct single-bit errors
3. **CRC step by step:** modulo-2 long division with every XOR shown; receiver-side check of any frame you type in
4. **Noisy channel:** send a frame through the channel with chosen bit positions flipped, N random flips, or a burst error,
   and see whether the receiver detects it (or is fooled)
5. **Detection experiment:** thousands of random messages for one scheme and error type
6. **Comparison table:** all schemes against all error types, optional CSV export
7. **Standard CRC-8 / CRC-16 / CRC-32** of text, with self-test against standard test vectors (bitwise and table-driven CRC-32)

## Build and run
```
make                          # needs gcc and make (Linux, WSL or MinGW)
./errsim                      # interactive menu
make test                     # 39 known-answer and property tests
python3 tests/cross_check.py  # cross-check against independent implementations
```
Command-line shortcuts:
```
./errsim crc 1101011011 10011         # remainder 1110, frame 11010110111110
./errsim crccheck 11010110111110 10011
./errsim parity even 1011001
./errsim parity2d 4 10110100
./errsim std "123456789"
./errsim selftest
./errsim --seed 42 compare 64 20000 [--csv]
```
`--seed N` makes the random errors repeatable.

## Worked example (CRC)
Data `1101011011`, generator `10011` (x^4 + x + 1):
```
Append 4 zeros: 1101011011 0000
Step 1:
  1101011011 0000
  10011
  -----
  0100111011 0000
...
Remainder = 1110        -> transmitted frame 11010110111110
```
The receiver divides the whole frame by the generator; a zero remainder means no error was detected.

## Measured detection rates (seed 42, 64-bit messages, 20,000 trials per cell)
```
Scheme                     1 bit    2 bits    3 bits    5 bits   burst 4   burst 8  burst 16  burst 32
Even parity             100.0000    0.0000  100.0000  100.0000   49.8550   49.9200   49.8700   50.1400
2D parity (8 col)       100.0000  100.0000  100.0000  100.0000  100.0000  100.0000   99.9650   99.9900
CRC-4  (x^4+x+1)        100.0000   94.5050   93.2000   93.8250  100.0000   93.8150   93.6450   93.9950
CRC-8  (0x07)           100.0000  100.0000  100.0000  100.0000  100.0000  100.0000   99.6050   99.7300
CRC-16 (CCITT)          100.0000  100.0000  100.0000  100.0000  100.0000  100.0000  100.0000  100.0000
CRC-32 (IEEE)           100.0000  100.0000  100.0000  100.0000  100.0000  100.0000  100.0000  100.0000
```
What the numbers show:
- Parity detects every odd number of flipped bits and **no** even number. Bursts are caught about half the time.
- A CRC of degree r detects **every** burst up to r bits. Longer bursts escape with probability about 2^-r
  (CRC-8: about 0.39%, measured 0.38-0.41% over 200,000 trials).
- A short CRC can miss some 2-bit errors on long messages (CRC-4 on 68-bit frames), because x^4+x+1 divides
  x^k + 1 for k = 15. CRC-16 and CRC-32 do not at these lengths.
- 2D parity detects every error of up to 3 bits and can correct single-bit errors.

## Project structure
```
main.c        menu, user input, command-line modes
bits.c/h      bit-string helpers
parity.c/h    single parity and 2D parity (encode, check, locate, print)
crc.c/h       modulo-2 division with step trace; CRC-8/16/32 over bytes
scheme.c/h    one interface (encode / check) over all schemes
channel.c/h   error models: chosen positions, random bits, bursts
experiment.c/h  Monte Carlo trials and the comparison table
tests/        run_tests.sh (39 checks), cross_check.py
Makefile
```

## How it works
- **Parity bit:** count the 1s; append a bit so the total is even (or odd).
- **2D parity:** a parity bit per row and per column. One bad row and one bad column pinpoint a single flipped bit.
- **CRC:** append r zeros (r = degree of the generator), divide by the generator using XOR, append the remainder.
  Division is done on bit strings so every step can be shown.
- **Burst error of length L:** the first and last bit are flipped and each bit between flips with probability 1/2.
- **Undetected error:** the frame was corrupted but the receiver's check still passes.

## Testing
- 39 known-answer and property tests, including textbook CRC examples, invalid input handling,
  guaranteed detection properties (for example, 0% parity detection of 2-bit errors, 100% CRC-16 detection of
  bursts up to 16 bits) and reproducibility with a fixed seed.
- 500 random CRC cases (generators of 2 to 33 bits, messages of 1 to 200 bits) match an independent
  Python integer-arithmetic implementation.
- CRC-16 and CRC-32 of 300 random strings match Python's `binascii` and `zlib`.
- Standard test vector `"123456789"`: CRC-8 0xF4, CRC-16/CCITT 0x29B1, CRC-32 0xCBF43926.

## Ideas to extend
- Add CRC to the chat and file transfer project: send a CRC-32 with every file and verify on arrival
- Hamming code (7,4) with single-bit correction
- Internet checksum (16-bit one's complement)
- Stop-and-Wait ARQ: retransmit when the CRC fails
- Compare bitwise and table-driven CRC speed on large files
