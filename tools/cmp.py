#!/usr/bin/env python3
"""Compare two test outputs (apple.txt ours.txt): per tag group, count equal lines; floats may differ by --ulp."""
import sys, struct, collections, re, hashlib
def parse(path):
    d = collections.OrderedDict()
    for ln in open(path):
        ln = ln.rstrip("\n")
        if not ln: continue
        k, _, v = ln.partition(" ")
        d[k] = v
    return d
def ulps(a, b):
    try:
        x, y = float.fromhex(a), float.fromhex(b)
    except (ValueError, OverflowError):
        return None
    if x == y or (x != x and y != y): return 0
    ix = struct.unpack("<q", struct.pack("<d", x))[0]; iy = struct.unpack("<q", struct.pack("<d", y))[0]
    if ix < 0: ix = -(1 << 63) - ix
    if iy < 0: iy = -(1 << 63) - iy
    return abs(ix - iy)
def near(a, b, eps):
    fa, fb = a.split(), b.split()
    if len(fa) != len(fb): return False
    for p, q in zip(fa, fb):
        if p == q: continue
        try: x, y = float.fromhex(p), float.fromhex(q)
        except (ValueError, OverflowError): return False
        if abs(x - y) > eps * max(1.0, abs(x), abs(y)): return False
    return True
def same(a, b, tol):
    if a == b: return True, 0
    fa, fb = a.split(), b.split()
    if len(fa) != len(fb): return False, None
    worst = 0
    for p, q in zip(fa, fb):
        if p == q: continue
        u = ulps(p, q)
        if u is None: return False, None
        worst = max(worst, u)
    return worst <= tol, worst
def group(k):
    return re.sub(r"\d+", "#", k)
# live input state of the window server: Apple's own answers change from run to run
VOLATILE = re.compile(r"^ev\.")
def mark(k, y):
    return "%s %s" % (k, hashlib.sha1(y.encode("utf-8", "replace")).hexdigest()[:8])
def main():
    known_path = write_path = None
    for opt in ("--known", "--write-known"):
        if opt in sys.argv:
            i = sys.argv.index(opt)
            if opt == "--known": known_path = sys.argv[i + 1]
            else: write_path = sys.argv[i + 1]
            del sys.argv[i:i + 2]
    a, b = parse(sys.argv[1]), parse(sys.argv[2])
    tol = int(sys.argv[3]) if len(sys.argv) > 3 else 0
    stats = collections.OrderedDict(); bad = []; maxulp = 0
    for k in a:
        g = group(k); s = stats.setdefault(g, [0, 0])
        s[1] += 1
        if k not in b: bad.append((k, a[k], "<missing>")); continue
        ok, u = same(a[k], b[k], tol)
        if u: maxulp = max(maxulp, u)
        if ok: s[0] += 1
        else: bad.append((k, a[k], b[k]))
    for k in b:
        if k not in a: bad.append((k, "<missing>", b[k]))
    tot = sum(s[1] for s in stats.values()); eq = sum(s[0] for s in stats.values())
    for g, (e, n) in stats.items():
        if e != n: print("GROUP %-28s %d/%d equal" % (g, e, n))
    for k, x, y in bad[:int(sys.argv[4]) if len(sys.argv) > 4 else 40]:
        print("DIFF %s\n   apple %s\n   ours  %s" % (k, x, y))
    near_ok = sum(1 for k in a if k in b and near(a[k], b[k], 1e-12))
    print("SUMMARY %d/%d lines equal (ulp tolerance %d, worst seen %d); %d/%d equal within 1e-12 relative" % (eq, tot, tol, maxulp, near_ok, tot))
    marks = {mark(k, y): (k, x, y) for k, x, y in bad if not VOLATILE.match(k)}
    if write_path:
        with open(write_path, "w") as f:
            f.write("".join(m + "\n" for m in sorted(marks)))
        print("wrote %d known differences to %s" % (len(marks), write_path))
    if known_path:
        known = set(open(known_path).read().split("\n")) - {""}
        new = [marks[m] for m in marks if m not in known]
        gone = len(known - set(marks))
        for k, x, y in new[:60]:
            print("NEW %s\n   apple %s\n   ours  %s" % (k, x, y))
        print("KNOWN %d differences listed in %s: %d new, %d no longer seen" % (len(known), known_path, len(new), gone))
        sys.exit(1 if new else 0)
    sys.exit(0 if not bad else 1)
main()
