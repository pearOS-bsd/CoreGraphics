#!/bin/sh
# Build and run the differential test on a Mac: Apple's CoreGraphics, ours linked in, ours interposed.
# usage (from the repository root): sh tools/diff-run.sh [section ...]     default: all events
[ $# -gt 0 ] || set -- all events
O=build/diff
mkdir -p $O
make build/test_apple build/test_ours build/libpearCG_interpose.dylib > $O/build.log 2>&1 || { tail -30 $O/build.log; exit 1; }
: > $O/apple.txt; : > $O/apple.err; : > $O/ours.txt; : > $O/ours.err; : > $O/interposed.txt; : > $O/interposed.err
# each section on its own, so that a crash does not lose the others
for s in "$@"; do
  ./build/test_apple $s >> $O/apple.txt 2>> $O/apple.err || echo "apple $s failed, status $?"
  ./build/test_ours $s >> $O/ours.txt 2>> $O/ours.err || echo "ours $s failed, status $?"
  DYLD_INSERT_LIBRARIES=$PWD/build/libpearCG_interpose.dylib ./build/test_apple $s >> $O/interposed.txt 2>> $O/interposed.err || echo "interposed $s failed, status $?"
done
grep -q "OVERRIDE ours-loaded" $O/interposed.err || echo "WARNING: override not proven"
echo "== static";     python3 tools/cmp.py $O/apple.txt $O/ours.txt 0 40 | tee $O/cmp-static.txt
echo "== interposed"; python3 tools/cmp.py $O/apple.txt $O/interposed.txt 0 0 | tee $O/cmp-interposed.txt
