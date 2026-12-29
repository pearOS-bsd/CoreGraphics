#!/usr/bin/env python3
"""macOS: which public CoreGraphics functions are not code of CoreGraphics but re-exports of another library.
usage: reexports.py > docs/reexports.tsv   (columns: CG name, name in the other library, library)"""
import glob, re, subprocess

sdk = subprocess.check_output(["xcrun", "--show-sdk-path"], text=True).strip()
names = set()
for f in glob.glob(sdk + "/System/Library/Frameworks/CoreGraphics.framework/Headers/*.h"):
    t = re.sub(r"/\*.*?\*/", "", open(f, errors="replace").read(), flags=re.S)
    names.update(re.findall(r"CG_EXTERN\s+[^;{}]*?\b(CG\w+)\s*\(", t))
out = subprocess.check_output(["dyld_info", "-exports", "/System/Library/Frameworks/CoreGraphics.framework/CoreGraphics"], text=True)
found = {}
for name, other, lib in re.findall(r"\[re-export\] _(\w+) \((?:_(\w+) )?from (\w+)\)", out):
    if name in names:
        found[name] = (other or name, lib)
for name in sorted(found):
    print("%s\t%s\t%s" % (name, *found[name]))
