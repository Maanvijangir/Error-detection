#!/bin/bash
# Known-answer and property tests. Run from the project folder: make test
BIN=./errsim
pass=0; fail=0

# val "<command args>" "<label>"  -> prints the value after "label:"
val() { $BIN $1 2>/dev/null | awk -F': *' -v l="$2" '$1==l{print $2; exit}'; }

expect() {   # expect "<description>" "<got>" "<want>"
    if [ "$2" == "$3" ]; then pass=$((pass+1)); else fail=$((fail+1)); echo "FAIL: $1 (got '$2', want '$3')"; fi
}

# ---- CRC textbook examples ----
expect "CRC 1101011011 / 10011"   "$(val 'crc 1101011011 10011' Remainder)" "1110"
expect "frame 1101011011 / 10011" "$(val 'crc 1101011011 10011' Frame)"     "11010110111110"
expect "CRC 1001 / 1011"          "$(val 'crc 1001 1011' Remainder)"        "110"
expect "frame 1001 / 1011"        "$(val 'crc 1001 1011' Frame)"            "1001110"
expect "CRC 100100 / 1101"        "$(val 'crc 100100 1101' Remainder)"      "001"
expect "polynomial text"          "$($BIN crc 1101011011 10011 | grep -o 'x^4 + x + 1')" "x^4 + x + 1"

# ---- CRC receiver check ----
$BIN crccheck 11010110111110 10011 >/dev/null; expect "valid frame accepted" "$?" "0"
$BIN crccheck 11010110111111 10011 >/dev/null; expect "1-bit error detected" "$?" "2"
$BIN crccheck 11110110111110 10011 >/dev/null; expect "1-bit error (other position)" "$?" "2"

# ---- single parity ----
expect "even parity 1011001" "$(val 'parity even 1011001' 'Parity bit')" "0"
expect "odd parity 1011001"  "$(val 'parity odd 1011001'  'Parity bit')" "1"
expect "even parity 1110000" "$(val 'parity even 1110000' 'Parity bit')" "1"
expect "even parity frame"   "$(val 'parity even 1110000' Frame)"        "11100001"

# ---- 2D parity ----
expect "2D parity frame" "$(val 'parity2d 4 10110100' Frame)" "101110100111110"
$BIN parity2d 3 10110100 >/dev/null 2>&1; expect "2D parity rejects bad length" "$?" "1"

# ---- invalid input ----
for bad in "crc 10102 10011" "crc 1011 0011" "crc 1011 1" "parity maybe 101" "crccheck 11 10011"; do
    $BIN $bad >/dev/null 2>&1
    if [ $? -ne 0 ]; then pass=$((pass+1)); else fail=$((fail+1)); echo "FAIL: '$bad' should be rejected"; fi
done

# ---- standard CRCs ----
$BIN selftest >/dev/null; expect "standard CRC self-test" "$?" "0"
expect "CRC-32 of 123456789" "$($BIN std 123456789 | awk '/CRC-32/{print $2}')" "0xCBF43926"
expect "CRC-16 of 123456789" "$($BIN std 123456789 | awk '/CRC-16/{print $2}')" "0x29B1"
expect "CRC-8 of 123456789"  "$($BIN std 123456789 | awk '/CRC-8/{print $2}')"  "0xF4"

# ---- detection-rate properties (guaranteed by theory, must be exactly 100 / 0) ----
csv=$($BIN --seed 5 compare 64 3000 --csv)
cell() { echo "$csv" | awk -F, -v r="$1" -v c="$2" '$1==r{print $c}'; }
# columns: 2=1bit 3=2bits 4=3bits 5=5bits 6=burst4 7=burst8 8=burst16 9=burst32
expect "even parity detects 1-bit"       "$(cell 'Even parity' 2)" "100.0000"
expect "even parity misses 2-bit"        "$(cell 'Even parity' 3)" "0.0000"
expect "even parity detects 3-bit"       "$(cell 'Even parity' 4)" "100.0000"
expect "even parity misses even bursts"  "$(cell 'Even parity' 6 | awk '$1>99{print "high"}')" ""
expect "2D parity detects 1-3 bit"       "$(cell '2D parity (8 col)' 2),$(cell '2D parity (8 col)' 3),$(cell '2D parity (8 col)' 4)" "100.0000,100.0000,100.0000"
expect "CRC-4 detects bursts <= 4"       "$(cell 'CRC-4  (x^4+x+1)' 6)" "100.0000"
expect "CRC-8 detects bursts <= 8"       "$(cell 'CRC-8  (0x07)' 6),$(cell 'CRC-8  (0x07)' 7)" "100.0000,100.0000"
expect "CRC-16 detects 1-3 bit errors"   "$(cell 'CRC-16 (CCITT)' 2),$(cell 'CRC-16 (CCITT)' 3),$(cell 'CRC-16 (CCITT)' 4)" "100.0000,100.0000,100.0000"
expect "CRC-16 detects bursts <= 16"     "$(cell 'CRC-16 (CCITT)' 6),$(cell 'CRC-16 (CCITT)' 7),$(cell 'CRC-16 (CCITT)' 8)" "100.0000,100.0000,100.0000"
expect "CRC-32 detects 1-5 bit errors"   "$(cell 'CRC-32 (IEEE)' 2),$(cell 'CRC-32 (IEEE)' 3),$(cell 'CRC-32 (IEEE)' 4),$(cell 'CRC-32 (IEEE)' 5)" "100.0000,100.0000,100.0000,100.0000"
expect "CRC-32 detects bursts <= 32"     "$(cell 'CRC-32 (IEEE)' 6),$(cell 'CRC-32 (IEEE)' 7),$(cell 'CRC-32 (IEEE)' 8),$(cell 'CRC-32 (IEEE)' 9)" "100.0000,100.0000,100.0000,100.0000"

# same seed must give the same table
expect "reproducible with --seed" "$($BIN --seed 5 compare 64 3000 --csv | md5sum)" "$(echo "$csv" | md5sum)"

# ---- interactive menu: noisy channel, 2-bit error is invisible to parity but not to CRC ----
out=$(printf '4\n1\n10110010\n2\n3 5\n0\n' | $BIN)
if echo "$out" | grep -q "UNDETECTED ERROR"; then pass=$((pass+1)); else fail=$((fail+1)); echo "FAIL: parity should miss a 2-bit error"; fi
out=$(printf '4\n4\n10011\n10110010\n2\n3 5\n0\n' | $BIN)
if echo "$out" | grep -q "ERROR DETECTED"; then pass=$((pass+1)); else fail=$((fail+1)); echo "FAIL: CRC should catch the same 2-bit error"; fi
out=$(printf '4\n3\n4\n10110100\n2\n1\n0\n' | $BIN)    # 2D parity, bit 1 flipped -> corrected
if echo "$out" | grep -q "single-bit error located at row 1, column 1 - corrected"; then pass=$((pass+1)); else fail=$((fail+1)); echo "FAIL: 2D parity correction"; fi

echo "Passed: $pass   Failed: $fail"
[ $fail -eq 0 ]
