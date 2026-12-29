#!/usr/bin/env python3
"""Writes test/fonts/pcgtest.ttf: a small TrueType font of our own whose glyphs are simple shapes, so a test can read
how text is rasterised.  No dependencies.  BSD-2-Clause."""
import struct, sys

UPEM = 1000
def rect(x0, y0, x1, y1): return [(x0, y0, 1), (x0, y1, 1), (x1, y1, 1), (x1, y0, 1)]
GLYPHS = [  # name, character, advance, contours of (x, y, on-curve)
    (".notdef", None, 500, []),
    ("space", " ", 250, []),
    ("square", "A", 1000, [rect(0, 0, 1000, 1000)]),
    ("vbar", "B", 500, [rect(100, 0, 200, 700)]),
    ("hbar", "C", 500, [rect(0, 100, 700, 200)]),
    ("triangle", "D", 800, [[(0, 0, 1), (350, 700, 1), (700, 0, 1)]]),
    ("round", "E", 800, [[(350, 0, 1), (0, 0, 0), (0, 350, 1), (0, 700, 0), (350, 700, 1), (700, 700, 0), (700, 350, 1), (700, 0, 0)]]),
    ("stem", "F", 600, [rect(100, -200, 400, 700)]),
]

def glyf(contours):
    if not contours: return b""
    pts = [p for c in contours for p in c]
    xs, ys = [p[0] for p in pts], [p[1] for p in pts]
    out = struct.pack(">hhhhh", len(contours), min(xs), min(ys), max(xs), max(ys))
    end = -1
    for c in contours:
        end += len(c); out += struct.pack(">H", end)
    out += struct.pack(">H", 0) + bytes(1 if p[2] else 0 for p in pts)
    for i in (0, 1):
        last = 0
        for p in pts:
            out += struct.pack(">h", p[i] - last); last = p[i]
    return out + b"\0" * (-len(out) % 4)

def main(path):
    n = len(GLYPHS)
    data = [glyf(g[3]) for g in GLYPHS]
    loca, off = [], 0
    for d in data: loca.append(off); off += len(d)
    loca.append(off)
    chars = sorted((ord(g[1]), i) for i, g in enumerate(GLYPHS) if g[1])
    segs = [(c, c, (i - c) & 0xffff) for c, i in chars] + [(0xffff, 0xffff, 1)]
    k = len(segs)
    sub = struct.pack(">HHHHHHH", 4, 16 + 8 * k, 0, 2 * k, 0, 0, 0)
    sub += b"".join(struct.pack(">H", s[1]) for s in segs) + b"\0\0"
    sub += b"".join(struct.pack(">H", s[0]) for s in segs) + b"".join(struct.pack(">H", s[2]) for s in segs) + b"\0\0" * k
    cmap = struct.pack(">HHHHI", 0, 1, 3, 1, 12) + sub
    names = {1: "PCG Test", 2: "Regular", 4: "PCG Test Regular", 6: "PCGTest-Regular"}
    recs, strs = b"", b""
    for i, s in names.items():
        e = s.encode("utf-16-be"); recs += struct.pack(">HHHHHH", 3, 1, 0x409, i, len(e), len(strs)); strs += e
    name = struct.pack(">HHH", 0, len(names), 6 + len(recs)) + recs + strs
    post = struct.pack(">IiHHIIIII", 0x20000, 0, 0xff9c, 50, 0, 0, 0, 0, 0) + struct.pack(">H", n)
    post += b"".join(struct.pack(">H", 0 if i == 0 else 3 if g[0] == "space" else 258 + i) for i, g in enumerate(GLYPHS))
    post += b"".join(bytes([len(g[0])]) + g[0].encode() for i, g in enumerate(GLYPHS) if i and g[0] != "space")
    # the index of a custom name counts only the custom ones
    idx, c = [], 0
    for i, g in enumerate(GLYPHS):
        if i == 0: idx.append(0)
        elif g[0] == "space": idx.append(3)
        else: idx.append(258 + c); c += 1
    post = post[:34] + b"".join(struct.pack(">H", v) for v in idx) + post[34 + 2 * n:]
    tables = {
        b"OS/2": struct.pack(">HhHHHhhhhhhhhhhh10sIIII4sHHHhhhHHIIhhHHH", 4, 600, 400, 5, 0, 650, 600, 0, 75, 650, 600, 0, 350, 50, 250, 0, b"\0" * 10,
                             1, 0, 0, 0, b"PCG ", 0x40, 32, 70, 800, -200, 90, 1000, 200, 1, 0, 500, 700, 0, 32, 1),
        b"cmap": cmap,
        b"glyf": b"".join(data),
        b"head": struct.pack(">IIIIHHqqhhhhHHhhh", 0x10000, 0x10000, 0, 0x5F0F3CF5, 3, UPEM, 0, 0, 0, -200, 1000, 1000, 0, 8, 2, 1, 0),
        b"hhea": struct.pack(">IhhhHhhhhhhhhhhhH", 0x10000, 800, -200, 90, 1000, 0, 0, 1000, 1, 0, 0, 0, 0, 0, 0, 0, n),
        b"hmtx": b"".join(struct.pack(">Hh", g[2], min((p[0] for c in g[3] for p in c), default=0)) for g in GLYPHS),
        b"loca": b"".join(struct.pack(">I", o) for o in loca),
        b"maxp": struct.pack(">IHHHHHHHHHHHHHH", 0x10000, n, 8, 1, 0, 0, 2, 0, 0, 0, 0, 0, 0, 0, 0),
        b"name": name,
        b"post": post,
    }
    font = struct.pack(">IHHHH", 0x10000, len(tables), 128, 3, 16 * len(tables) - 128)
    body, at = b"", 12 + 16 * len(tables)
    for tag in sorted(tables):
        d = tables[tag]; pad = d + b"\0" * (-len(d) % 4)
        font += struct.pack(">4sIII", tag, sum(struct.unpack(">%dI" % (len(pad) // 4), pad)) & 0xffffffff, at + len(body), len(d))
        body += pad
    open(path, "wb").write(font + body)

main(sys.argv[1] if len(sys.argv) > 1 else "test/fonts/pcgtest.ttf")
