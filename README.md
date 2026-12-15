# CoreGraphics

CoreGraphics: contexts, paths, images, colour spaces, PDF.

**Status: first slice done (branch `feature/cg-slice-geometry-bitmap`, not merged): 112 of the 727 public CoreGraphics functions (15 %), compared with Apple's own on a macOS runner.**  It is one piece of a cache of our own for pearOS (see `docs/development/CACHE-LIBRARIES.md` in https://github.com/pearOS-bsd/docs).

Source: our own code, fitted to Apple's measured output; the Onyx2D/Cocotron sources under `upstream/` (MIT) were read, not used yet.

## Upstream sources (starting point)
`upstream/` holds unmodified source of other open projects (see [PROVENANCE.md](PROVENANCE.md): origin, commit, licence), taken so that this repository starts from working code instead of from nothing.  Our own work goes beside it, not inside it.
The survey of the projects these come from: https://github.com/pearOS-bsd/docs/blob/main/development/EXISTING-PROJECTS.md

## The slice (`src/`, `include/pcg.h`)
Exports under Apple's real names (`CGRectUnion`, `CGContextFillRect`, ...), Apple's data layout (LP64, `double` CGFloat), real CoreFoundation objects when built with `-DPCG_USE_CF` (so `CFRetain`, `CFRelease`, `CFGetTypeID`, `CFEqual` work on them).

| file | what | functions |
|---|---|---|
| `CGGeometry.c` | CGPoint, CGSize, CGRect (all the `CGRect*` functions, the null/infinite rects) | 24 + 5 data symbols |
| `CGAffineTransform.c` | the 16 functions of CGAffineTransform.h except the macOS 13 decomposition pair | 14 |
| `CGColorSpace.c`, `CGColor.c` | DeviceRGB/Gray/CMYK, 9 named spaces (components, model, name; **no ICC data, no conversion between spaces**), CGColor create/copy/compare/components | 23 (10 + 13) |
| `CGPath.c` | CGPath and CGMutablePath: move/line/quad/curve/close, rect, ellipse, rounded rect, arc, lines, add path, bounding boxes, apply | 26 (of 46) |
| `CGBitmapContext.c` | 8 bits per component bitmap contexts (RGB premultiplied/skip, first/last, 32 little/big; gray), `FillRect`, `ClearRect`, `ClipToRect` (rectangular clips), CTM calls, gstate stack, alpha, copy blend | 25 (7 of 13 bitmap, 18 of 127 CGContext functions) |

Not in the slice: PDF, images (CGImage, CGDataProvider), gradients, shadings, layers, fonts and text, stroking and filling arbitrary paths (no rasteriser yet: the Onyx2D sources are the candidate), displays, events, colour management (ICC), 16-bit and float bitmaps.  `tools/inventory.py` prints the exact list per header on a Mac (artifact `inventory.txt` of the CI run).

## How it is tested against Apple (`test/slice_test.c`, `tools/cmp.py`)
One program, 4,700 lines of output (hex floats, pixel bytes, path elements).  `.github/workflows/cg-diff.yml` on a macOS runner:
1. builds it against **Apple's** CoreGraphics and runs it (`apple.txt`);
2. builds it against **ours** (static, real CF objects) and runs it (`ours.txt`);
3. builds ours as a dylib that replaces Apple's functions with `__DATA,__interpose` and runs the Apple-linked program under `DYLD_INSERT_LIBRARIES` (`interposed.txt`); the run is only accepted when the library's call counter (`pcg_calls`) is found with `dlsym`, which proves the override loaded (OVERRIDE ours-loaded calls=34k);
4. `cmp.py` diffs and prints per group how many lines are equal.
`make build/test_ours` runs the same program with no CoreFoundation on Linux/FreeBSD (ubuntu job; FreeBSD 14.5 VM checked by hand).

### Result (2026-12-15, macos-latest arm64, run of the last commit)
**4,449 of 4,715 lines identical (94.4 %); 4,611 (97.8 %) within 1e-12 relative.**  Static and interposed give the same numbers.  Fully equal groups: geometry (all rect/point/size functions incl. null, infinite, negative sizes), affine transform (concat, translate, scale, rotate, invert, apply to point/size/rect: bit for bit, including the fused multiply-add Apple's arm64 code uses), colour/colour space API, bitmap byte order and row alignment (32 bytes), source-over blending at 8 bits (572 of 572 colour/alpha pixels), clip, clear, CTM, gstate, ellipse and rectangle paths, path element sequences.

Known differences (each is a group in `cmp-*.txt`, nothing hidden):
* fractional edge coverage: 2 of 60 rows (Apple's coverage is not the plain area; fit is approximate), 2 of 8 gray rows with alpha;
* `CGPathGetPathBoundingBox` of curves: Apple's value is 2^-44 off the exact extremum (it does not solve the cubic exactly), ours is exact;
* rounded rect and arc points: Apple's construction carries ~1e-16 noise (e.g. 1e-54 instead of 0); same structure and count (rrect 25/26, arc 26/26 counts), numbers equal only within 1e-12 for part of them; 8 of 26 arc `bbox` differ;
* Generic RGB / sRGB colours drawn into a DeviceRGB bitmap: Apple converts through colour management (red `ff0000` becomes `ff2600`), ours copies components (6 of 8 pixels differ);
* 16-bit-per-component bitmap contexts: Apple creates them, ours returns NULL;
* `CGAffineTransformDecompose` / `MakeWithComponents` left out: the first fit did not match and a wrong function is worse than none.

## Taking Apple's place
* Verified: on a macOS runner (SIP on) a program linked against Apple's CoreGraphics ran with ours interposed and printed the same output (above).
* Not done: replacing the cached CoreGraphics system-wide on the Mac VM or on pearOS.  The Mac VM was held by another run (`/tmp/macvm.lock`) and had 5 GB free, below the 10 GB rule.  The slice is a small part of CoreGraphics (15 % of the functions, none of the drawing of paths, text or images), so the original stays in place; the interposer is the safe way to try it on a program that uses only these calls.

## Upstream sources (starting point)
`upstream/` holds unmodified source of other open projects (see [PROVENANCE.md](PROVENANCE.md): origin, commit, licence), taken so that this repository starts from working code instead of from nothing.  Our own work goes beside it, not inside it.
The survey of the projects these come from: https://github.com/pearOS-bsd/docs/blob/main/development/EXISTING-PROJECTS.md
