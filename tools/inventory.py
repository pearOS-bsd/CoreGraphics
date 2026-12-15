#!/usr/bin/env python3
"""macOS: list the public CoreGraphics functions of the SDK headers, check each is exported by Apple's library
(dlsym) and say which ones our slice implements.  Usage: inventory.py <pcg_decls.h>  (writes inventory.txt on stdout)"""
import re, subprocess, glob, ctypes, sys, collections
sdk = subprocess.check_output(["xcrun", "--show-sdk-path"], text=True).strip()
hdr = sdk + "/System/Library/Frameworks/CoreGraphics.framework/Headers"
ours = set(re.findall(r"PCG\((\w+)\)\s*\(", open(sys.argv[1]).read()))
lib = ctypes.CDLL("/System/Library/Frameworks/CoreGraphics.framework/CoreGraphics")
byfile = collections.OrderedDict()
for f in sorted(glob.glob(hdr + "/*.h")):
    t = open(f, errors="replace").read()
    t = re.sub(r"/\*.*?\*/", "", t, flags=re.S)
    names = sorted(set(re.findall(r"CG_EXTERN\s+[^;{}]*?\b(CG\w+)\s*\(", t)))
    if names: byfile[f.split("/")[-1]] = names
tot = exp = have = 0
for f, names in byfile.items():
    h = sum(1 for n in names if n in ours)
    tot += len(names); have += h
    print("%-34s functions %3d  ours %3d" % (f, len(names), h))
allnames = [n for v in byfile.values() for n in v]
miss = [n for n in ours if not hasattr(lib, n) and n not in ("CGPointMake", "CGSizeMake", "CGRectMake", "CGVectorMake")]
print("TOTAL public functions in SDK headers: %d; implemented by the slice: %d (%.1f%%)" % (tot, have, 100.0 * have / max(tot, 1)))
print("ours but not exported by Apple's library (should be none):", miss)
extra = sorted(n for n in ours if n not in allnames)
print("ours but not found by the header scan:", extra)
