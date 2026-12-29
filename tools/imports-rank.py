#!/usr/bin/env python3
"""macOS: count how many programs and frameworks of this Mac import each CoreGraphics function that we lack.
usage: imports-rank.py include/pcg_decls.h [extra program or bundle ...] > missing.tsv
columns: name, programs (apps and command line tools) that import it, frameworks that import it."""
import collections, glob, os, re, subprocess, sys

ours = set(re.findall(r"PCG\((\w+)\)\s*\(", open(sys.argv[1]).read()))
sdk = subprocess.check_output(["xcrun", "--show-sdk-path"], text=True).strip()
names = set()
for f in glob.glob(sdk + "/System/Library/Frameworks/CoreGraphics.framework/Headers/*.h"):
    t = re.sub(r"/\*.*?\*/", "", open(f, errors="replace").read(), flags=re.S)
    names.update(re.findall(r"CG_EXTERN\s+[^;{}]*?\b(CG\w+)\s*\(", t))

def imports(path):
    p = subprocess.run(["dyld_info", "-imports", path], capture_output=True, text=True)
    return {m for m in re.findall(r"\s_(CG\w+)\s+\(from CoreGraphics\)", p.stdout) if m in names}

programs = sys.argv[2:]
for d in ("/System/Applications", "/System/Applications/Utilities", "/Applications", "/System/Library/CoreServices"):
    for app in glob.glob(d + "/*.app"):
        programs.append(app + "/Contents/MacOS/" + os.path.basename(app)[:-4])
frameworks = []
for d in ("/System/Library/Frameworks", "/System/Library/PrivateFrameworks"):
    for fw in glob.glob(d + "/*.framework"):
        n = os.path.basename(fw)[:-10]
        if n != "CoreGraphics":
            frameworks.append(fw + "/" + n)
count = {"program": collections.Counter(), "framework": collections.Counter()}
seen = {"program": 0, "framework": 0}
for kind, paths in (("program", programs), ("framework", frameworks)):
    for path in paths:
        got = imports(path)
        if got:
            seen[kind] += 1
        count[kind].update(got)
print("# functions in the SDK headers %d, ours %d, missing %d; programs with CoreGraphics imports %d, frameworks %d"
      % (len(names), len(names & ours), len(names - ours), seen["program"], seen["framework"]))
for n in sorted(names - ours, key=lambda n: (-count["program"][n], -count["framework"][n], n)):
    print("%s\t%d\t%d" % (n, count["program"][n], count["framework"][n]))
