#!/usr/bin/env python3
"""Pi4000: the small discs of tests/test_chd.c, made with MAME's chdman.
   make-chd.py DIR  - writes the .chd files; the test knows the contents by the same rules."""
import os, struct, subprocess, sys, tempfile

out = os.path.abspath(sys.argv[1] if len(sys.argv) > 1 else os.path.dirname(__file__))
edc = []
for i in range(256):
    r = i
    for _ in range(8): r = r >> 1 ^ (0xD8018001 if r & 1 else 0)
    edc.append(r)
gf = [i << 1 ^ (0x11D if i & 0x80 else 0) for i in range(256)]
inv = [0] * 256
for i in range(256): inv[i ^ gf[i]] = i


def ecc(s, majors, minors, mult, inc, at):
    for a in range(majors):
        i, x, y = (a >> 1) * mult + (a & 1), 0, 0
        for _ in range(minors):
            t = s[12 + i]; i += inc
            if i >= majors * minors: i -= majors * minors
            x = gf[x ^ t]; y ^= t
        x = inv[gf[x] ^ y]
        s[at + a] = x; s[at + a + majors] = x ^ y


user = lambda i: bytes((i * 7 + j // 16 + (j * i >> 9)) & 0xff for j in range(2048))


def raw(i):
    b, l = (lambda v: v // 10 << 4 | v % 10), i + 150
    s = bytearray(b"\0" + b"\xff" * 10 + b"\0" + bytes([b(l // 4500), b(l // 75 % 60), b(l % 75), 1]) + user(i))
    r = 0
    for c in s: r = r >> 8 ^ edc[(r ^ c) & 0xff]
    s += struct.pack("<I", r) + bytes(8 + 276)
    ecc(s, 86, 24, 2, 86, 2076); ecc(s, 52, 43, 86, 88, 2248)
    return bytes(s)


def audio(n):                              # n: sector counted over all audio
    o = bytearray()
    for f in range(588):
        t = n * 588 + f
        tri = lambda p, h: (abs(t % p - p // 2) * 4 - p) * h // p
        o += struct.pack("<hh", tri(200, 12000) + (t * 37 & 15), tri(334, 9000) - (t * 11 & 7))
    return bytes(o)


with tempfile.TemporaryDirectory() as d:
    os.chdir(d)
    # track 1: 45 sectors of data; 2: 5 sectors of gap kept in the file, 30 of music; 3: a gap of 10 that is not in the file, 21 of music
    open("d.bin", "wb").write(b"".join(raw(i) for i in range(45)) + b"".join(audio(i) for i in range(56)))
    open("d.cue", "w").write('FILE "d.bin" BINARY\n  TRACK 01 MODE1/2352\n    INDEX 01 00:00:00\n'
                             '  TRACK 02 AUDIO\n    INDEX 00 00:00:45\n    INDEX 01 00:00:50\n'
                             '  TRACK 03 AUDIO\n    PREGAP 00:00:10\n    INDEX 01 00:01:05\n')
    open("u.iso", "wb").write(b"".join(user(i) for i in range(45)))
    for name, src, codec in (("lzma", "d.cue", "cdlz,cdfl"), ("zlib", "d.cue", "cdzl"), ("zstd", "d.cue", "cdzs"),
                             ("flac", "d.cue", "cdfl"), ("none", "u.iso", "none"), ("iso", "u.iso", "cdlz,cdzl,cdfl")):
        subprocess.run(["chdman", "createcd", "-f", "-i", src, "-o", out + "/" + name + ".chd", "-c", codec], check=True, stdout=subprocess.DEVNULL)
