#!/usr/bin/env python3
"""macOS: the lists the CoreGraphics.framework of pearOS is built from (names and constant values only).
usage: lists.py libpearCG.a     (writes reexports.tsv and imports.tsv next to this script)

reexports.tsv: what Apple's CoreGraphics re-exports from other libraries (name, name there, library).
imports.tsv:   what programs and frameworks of this Mac import from CoreGraphics and neither we define nor it
               re-exports (name, programs, frameworks, what it is, constant value, some of the programs)."""
import collections, glob, os, re, subprocess, sys

def run(*a, **kw):
    return subprocess.run(a, capture_output=True, text=True, errors="replace", **kw).stdout

here = os.path.dirname(os.path.abspath(__file__))
ours = set(re.findall(r"^[0-9a-f]+ [TSDC] _(\S+)$", run("nm", "-g", sys.argv[1]), re.M))
cg = "/System/Library/Frameworks/CoreGraphics.framework/CoreGraphics"
reex = {}
for name, other, lib in re.findall(r"\[re-export\] _(\S+) \((?:_(\S+) )?from (\w+)\)", run("dyld_info", "-exports", cg)):
    reex[name] = (other or name, lib)
with open(here + "/reexports.tsv", "w") as f:
    for n in sorted(reex):
        f.write("%s\t%s\t%s\n" % (n, *reex[n]))
programs = []
for d in ("/System/Applications", "/System/Applications/Utilities", "/Applications", "/System/Library/CoreServices",
          "/System/Library/CoreServices/Applications"):
    for app in glob.glob(d + "/*.app"):
        p = app + "/Contents/MacOS/" + os.path.basename(app)[:-4]
        if os.path.exists(p):
            programs.append(p)
frameworks = []
for d in ("/System/Library/Frameworks", "/System/Library/PrivateFrameworks"):
    for fw in glob.glob(d + "/*.framework"):
        n = os.path.basename(fw)[:-10]
        if n != "CoreGraphics":
            frameworks.append(fw + "/" + n)
count = {"p": collections.defaultdict(set), "f": collections.defaultdict(set)}
for kind, paths in (("p", programs), ("f", frameworks)):
    for path in paths:
        for m in re.findall(r"\s_(\S+)\s+(?:\[weak-import\]\s+)?\(from CoreGraphics\)", run("dyld_info", "-imports", path)):
            if m not in ours and m not in reex:
                count[kind][m].add(os.path.basename(path))
# Every other export of Apple's too: the shared cache binds to them through its patch table, which no list of imports
# shows, and dyld puts 0xbad4007 where a replacement lacks one.  Swift names are the overlay's and stay out.
everything = re.findall(r"^\s+0x[0-9A-Fa-f]+\s+_(\S+)", run("dyld_info", "-exports", cg), re.M)
exported = {n for n in everything if not n.startswith(("$", "_$", "_Z", "__swift", "OBJC_METACLASS"))} - ours - set(reex)
names = sorted(set(count["p"]) | set(count["f"]) | exported, key=lambda n: (-len(count["p"][n]), -len(count["f"][n]), n))
probe = here + "/symbols"
subprocess.check_call(["clang", "-O1", "-framework", "CoreFoundation", "-o", probe, here + "/symbols.c"])
kinds = {}  # one line a name
for line in run(probe, input="".join(n + "\n" for n in names)).splitlines():
    p = line.split("\t")
    kinds[p[0]] = (p[1], p[2] if len(p) > 2 else "")
os.remove(probe)
with open(here + "/imports.tsv", "w") as f:
    for n in names:
        k = kinds.get(n, ("unknown", ""))
        f.write("%s\t%d\t%d\t%s\t%s\t%s\n" % (n, len(count["p"][n]), len(count["f"][n]), k[0], k[1],
                                            ",".join(sorted(count["p"][n])[:6])))
print(len(reex), "re-exports,", len(names), "names missing")
