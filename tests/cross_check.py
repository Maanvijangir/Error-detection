"""Compares errsim with independent implementations on random inputs.
Usage (from the project folder):  python3 tests/cross_check.py
"""
import binascii, random, subprocess, zlib

def run(*args):
    out = subprocess.run(["./errsim", *args], capture_output=True, text=True).stdout
    return {l.split(":")[0].strip(): l.split(":", 1)[1].strip() for l in out.splitlines() if ":" in l}

def crc_int(data: str, gen: str) -> str:
    """Independent modulo-2 division using Python integers."""
    r = len(gen) - 1
    value = int(data + "0" * r, 2)
    g = int(gen, 2)
    for shift in range(value.bit_length() - len(gen), -1, -1):
        if (value >> (shift + r)) & 1:
            value ^= g << shift
    return format(value, f"0{r}b")

random.seed(3)
bad = 0
N = 500
for _ in range(N):
    glen = random.choice([2, 3, 4, 5, 9, 17, 33])
    gen = "1" + "".join(random.choice("01") for _ in range(glen - 2)) + "1" if glen > 2 else "11"
    data = "".join(random.choice("01") for _ in range(random.randint(1, 200)))
    got = run("crc", data, gen)
    want = crc_int(data, gen)
    ok = got["Remainder"] == want and got["Frame"] == data + want
    r = subprocess.run(["./errsim", "crccheck", got["Frame"], gen], capture_output=True).returncode
    if not ok or r != 0:
        bad += 1
        print("MISMATCH", data, gen, got, want)
print(f"CRC long division: {N - bad}/{N} random cases match the independent implementation")

bad = 0
M = 300
for _ in range(M):
    text = "".join(chr(random.randint(33, 126)) for _ in range(random.randint(1, 60)))
    got = subprocess.run(["./errsim", "std", text], capture_output=True, text=True).stdout
    c32 = int(next(l for l in got.splitlines() if l.startswith("CRC-32")).split()[1], 16)
    c16 = int(next(l for l in got.splitlines() if l.startswith("CRC-16")).split()[1], 16)
    if c32 != zlib.crc32(text.encode()) or c16 != binascii.crc_hqx(text.encode(), 0xFFFF):
        bad += 1
        print("MISMATCH", text)
print(f"CRC-16/CRC-32 vs zlib/binascii: {M - bad}/{M} random strings match")
