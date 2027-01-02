#!/bin/sh
# Build the Swift tests and run each against Apple's CoreGraphics and against our framework; any difference that is not
# listed below fails.  Run from the repository root on macOS 26.
set -u
O=build/swift-diff
mkdir -p $O
make framework > $O/build.log 2>&1 || { tail -30 $O/build.log; exit 1; }
status=0
for t in overlay region region_contour; do
  make build/swift/${t}_test > $O/$t.log 2>&1 || { tail -30 $O/$t.log; exit 1; }
  ./build/swift/${t}_test > $O/$t.apple 2>&1 || { echo "$t: Apple's run failed"; status=1; }
  DYLD_FRAMEWORK_PATH=$PWD/build ./build/swift/${t}_test > $O/$t.ours 2>&1 || { echo "$t: our run failed"; status=1; }
  # known: dashes cut on curves differ in the last printed digit (the C path code)
  for s in apple ours; do grep -v '^dashed ' $O/$t.$s > $O/$t.$s.cmp; done
  if diff $O/$t.apple.cmp $O/$t.ours.cmp > $O/$t.diff; then
    echo "$t: same ($(wc -l < $O/$t.apple.cmp) lines)"
  else
    echo "$t: DIFFERS"; head -40 $O/$t.diff | cut -c1-300; status=1
  fi
done
exit $status
