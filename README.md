# CoreGraphics

CoreGraphics: contexts, paths, images, colour spaces, PDF.

**Status (2027-01-01): 539 of the 727 public CoreGraphics functions exist here (74.1 %).**  190 of the 727 are not
CoreGraphics code on a Mac: they are re-exports of SkyLight (displays, events, event taps, window lists, window
levels; list in `docs/reexports.tsv`).  "Exists" does not mean "complete": see "What is done and what is not".  It is
one piece of a cache of our own for pearOS (see `docs/development/CACHE-LIBRARIES.md` in
https://github.com/pearOS-bsd/docs).  Nothing on pearOS uses it yet.

## CoreGraphics.framework

`make framework` (macOS) builds `build/CoreGraphics.framework` under Apple's install name, to load in place of Apple's
with `DYLD_FRAMEWORK_PATH`.  It re-exports what Apple's re-exports from SkyLight (`tools/framework/reexports.tsv`) and
has every name that programs and frameworks of macOS 26.7.2 import (`tools/framework/imports.tsv`, made by
`tools/framework/lists.py`).  The names we have not written are stubs: a function answers 0, and with
`PCG_STUB_TRACE=1` says once that it was called.  **It is not yet a replacement**: Apple's TextEdit, Calculator and
Preview load it and then stop (see "Round 16" in `docs/development/COREGRAPHICS-PARITY.md`).

### The Swift part (`src/swift`)

macOS 26 keeps the CoreGraphics Swift overlay inside CoreGraphics.framework, and programs import it from there.  With
the macOS 26 SDK `make framework` builds it in (with an older SDK the framework is built without it): the Apache-2.0
overlay of Swift 5.3.3 (pristine copy in `upstream/swift-overlay`), the members added since, `CoreGraphics.Region`, and
the re-export of the `CGFloat` names from `libswiftCoreFoundation`.  All 71 Swift names that programs of macOS 26.7.2
import are there; of Apple's 966 Swift exports about 330 are not (PDF object types, tone mapping, adaptive bitmap
contexts, rendering buffer providers, some property descriptors).  `sh tools/swift-diff.sh` runs the programs of
`test/swift` against Apple's library and ours and fails on a difference (the only one left out: the last printed digit
of dashes cut on curves).  A `CGRegion` holds 32 bit pixels, so `Region.infinite.cgRegion` stops at that range.

## Differential gate

CI compares Apple's answers with ours and fails on any differing line that `tools/known-<arch>.txt` does not list
(one line per known difference: test key and a hash of our answer; the `ev.` keys are live window server state and are
not gated).  A job also writes `known-<arch>.txt` into its artifact: after an intended change, copy it over
`tools/`.  Fewer differences never fail; shrink the lists when they shrink.

## What is done and what is not

The differential test (`sh tools/diff-run.sh` on a Mac, workflow `cg-diff.yml`) runs the same program against Apple's
library and ours and compares the output line by line: 31,857 of 34,262 lines equal on macOS 26.7.2 x86_64.

* **Equal to Apple in the test:** geometry, affine transforms (except Decompose / MakeWithComponents, missing),
  rectangle fills, source-over blending, dictionary representations, window levels, constant colours, colour space
  names and queries, data providers and consumers (creation, bytes, release), path apply with a block, CGFunction
  and CGDataConsumer lifecycle.
* **Close, with known pixel differences:** curve flattening and self-crossing fills, strokes (diagonal, thin, curved,
  sharp joins), image resampling (off by one), path and image-mask clipping (off by one), transparency layers and
  CGLayer (off by one), drawing without anti-aliasing (a few pixels at sharp tips).
* **Round 7 (2026-12-29):** shadows (`SetShadow`, `SetShadowWithColor`), axial and radial `CGShading`, stroked outlines
  (`CGPathCreateCopyByStrokingPath`, `ReplacePathWithStrokedPath`, straight lines equal element for element), colour
  matching between the named spaces (matrix and curve, no ICC data), fill and stroke colours matched to the destination.
* **PDF:** documents, pages, the object API, the content scanner, `CGContextDrawPDFPage` (TrueType and OpenType text,
  substitute fonts for the rest; no encryption, no CCITT/JBIG2 images, no text clipping) and `CGPDFContext` (text stays
  text with a subset of its font; Apple's library draws our files and extracts their text).
* **Text:** `CGFont` and the glyph drawing calls, with macOS font smoothing and origin rounding (below).  Differs: macOS
  snaps the heights of its system fonts to the pixel grid at many sizes up to 18, we do not; `CGFontGetStemV` is 0;
  CFF fonts without an OpenType wrapper are not read.  CoreText linked over this library passes its own comparison with
  the same counts as over Apple's.  SwiftUI `ImageRenderer` over it has not been run.
* **Round 10 (2027-01-01), by import demand:** content headroom (HDR) of images, colours and contexts,
  `CGContextDrawTiledImage`, masking colours, affine transform components, CMYK colour setters, `ContainsPoint` with the
  outline counted as inside, conic gradients, `CGColorSpaceCreateWithColorSyncProfile`, the PostScript converter (on
  macOS it reports success and writes nothing) and tagged PDF (`CGPDFContextBeginTag`).  Differs: conic gradient
  values by 1 or 2 (Apple dithers and answers alpha 254), tiled pictures that are scaled (the resampling difference).
* **Round 11 (2027-01-01):** `CGPDFContextSetOutline`, `CGPDFDocumentGetOutline` and
  `CGPDFContextAddDocumentMetadata` (21 of 21 test lines equal), and `CGColorConversionInfo` with `ConvertData` between
  RGB spaces at 8, 16 and 32 bit float (33 of 33).  Apple crashes on an outline item without a title or a destination;
  ours leaves it out.  Not done: `CGColorConversionInfoCreateForToneMapping`, path boolean operations, the PDF tag tree
  calls (`SetIDTree`, `SetParentTree`, `SetPageTagStructureTree`).
* **Round 12 (2027-01-01): path boolean operations** (`CGPathCreateCopyByUnioningPath`, `Intersecting`, `Subtracting`,
  `SymmetricDifference`, `CGPathCreateCopyByNormalizing`, `CGPathIntersectsPath`), as macOS does them: ClipperLib on a
  grid of integers, curves flattened with forward differences and rebuilt from the metadata of the points
  (`src/CGPathBoolean.c`).  On x86_64 all 5,895 test lines are equal within 1e-12, 5,849 bit for bit (the rest is the
  rounding noise of the rounded rect's own corners).  Not done: the line operations (`OfLineBy...`),
  `CGPathCreateSeparateComponents` and `CGPathCreateCopyByFlattening`.
* **Patterns:** coloured and stencil, phase, alpha as a group, whole-pixel steps with constant-spacing tiling.  Differs:
  Apple renders one cell and repeats it, here the callback draws every cell, so cells that overflow their bounds and
  rotated tilings are not equal.
* **ICC tables:** `mft1`/`mft2` profiles convert through their relative colorimetric tables; CMYK uses the Mac's
  Generic CMYK profile, read from the system when it is there (within 0.008 of Apple's sRGB answers).  `mAB`/`mBA`
  (version 4) tables are not read.
* **Colour spaces:** matrix and curve ICC profiles (read and written), calibrated, Lab, indexed, extended and linear
  copies, property lists (433 of 452 lines equal).
* **Known gaps:** bitmap contexts only with 8 bits per component.  Outlines of curves match in shape, not element by
  element; dashes are not applied to outlines; gradient colours and images in other colour spaces are not matched yet.

`tools/imports-rank.py` ranks the missing functions by how many programs and frameworks of a Mac import them;
`tools/reexports.py` regenerates `docs/reexports.tsv`.

Source: our own code, fitted to Apple's measured output; the Onyx2D/Cocotron sources under `upstream/` (MIT) were read, not used yet.

Round 5 (2026-12-16 evening): radial gradients fitted to Apple's x86_64 output (table size from distance + larger radius, dither columns `(x+1)>>1` for a plain circle, dither origin at the painted region): 756 of 768 probe rows equal (`gradprobe6`); `gradprobe7` (21 more shapes) written to test the open points.  New, not yet compared with Apple (macOS runner queue stayed full for hours): `CGPathAddRects/AddRelativeArc/AddArcToPoint/CreateCopyByTransformingPath/IsRect/ContainsPoint`, `CGContextAddLines/AddRects/AddArcToPoint`, `Convert*Space`, `SetFillColor/SetStrokeColor` and the colour space setters, `Flush/Synchronize`, text matrix/position/mode state (test sections `paths2`, `ctx2`).  About 214 of 727 functions named; the new ones count as implemented only after their group is equal in the diff.

## Round 3 (2026-12-16): path clipping, path state, gradients (started)
Added: `CGContextClip`, `CGContextEOClip`, `CGContextClipToRects`, `CGContextGetClipBoundingBox`, `CGContextIsPathEmpty`, `CGContextGetPathCurrentPoint`, `CGContextGetPathBoundingBox`, `CGContextCopyPath`, `CGContextDrawPath`, `CGContextFillRects`, `CGContextStrokeRectWithWidth`, `CGContextSetStrokeColorWithColor`, `CGGradient` (CreateWithColorComponents, Retain, Release, GetTypeID), `CGContextDrawLinearGradient`, `CGContextDrawRadialGradient` (geometry only, lookup-table rule not fitted yet); rotated `CGContextClipToRect` works.  190 of 727 functions named (26.1 %).
Measured against Apple on macos-15-intel (x86_64): 14,386 of 15,411 lines identical (93.3 %), static = interposed.  Path clip pixel rows 235/240, path state queries all equal, constant-colour gradients exact (Apple dithers gradients with a fixed 16 x 16 matrix, now in `CGBitmapContext.c`), full-range linear ramps not yet (see docs `development/COREGRAPHICS-PARITY.md`, Round 3).  Radial gradients and shadings are not there.
The comparison workflow now runs on `macos-latest` (arm64) and `macos-15-intel` (x86_64, what the Mac VM is).

## Round 2 (2026-12-16): images, resampling, dashes
New: `src/CGImage.c` (CGDataProvider, CGImage), `CGContextDrawImage`, `CGContextSet/GetInterpolationQuality`, `CGContextSetLineDash`, `CGBitmapContextCreateImage` and the bitmap-context getters.  Test sections `images` and `dashes` (probes: creation rules, 8 pixel formats x 12 placements x 5 destination formats, resampling kernels with impulse and step pictures, 2D weights, dashes of 10 patterns x 3 caps x 3 shapes).
Result of the last run (macos-latest): **8,419 of 9,107 lines identical (92.4 %); 8,592 (94.3 %) within 1e-12 relative**; static and interposed give the same numbers (override verified by the `pcg_calls` counter).  Per area: `CGImageCreate` validity 36 of 36 cases; image drawing 1:1, translucent, fractional offset, clipped, rotated 90 degrees, flipped, same-format NoneSkip copies: all identical; resampling at default/low quality: the kernel probes are identical except downscales at high/medium quality (the 2D impulse weights are identical in 4800 of 4800 values); dashes 654 of 720 pixel rows (all straight lines exact).
Known differences: colour values that are not 0 or 255 differ by 1 in about 2 of 32 interpolated values; fractional picture edges differ by 1 in some channels; sheared pictures; high/medium quality reductions; dashed closed paths at corners and caps on lines wider than 1 pixel; `CGDataProviderGetInfo` not implemented.  Details and the measured rules: `docs/development/COREGRAPHICS-PARITY.md` in the docs repository.
Taking Apple's place: still only the interposer on a macOS runner (the Mac VM lock file was present and the host had no free 10 GB when the round started; nothing was installed system-wide).

## Upstream sources (starting point)
`upstream/` holds unmodified source of other open projects (see [PROVENANCE.md](PROVENANCE.md): origin, commit, licence), taken so that this repository starts from working code instead of from nothing.  Our own work goes beside it, not inside it.
The survey of the projects these come from: https://github.com/pearOS-bsd/docs/blob/main/development/EXISTING-PROJECTS.md

## The slice (`src/`, `include/pcg.h`)
Exports under Apple's real names (`CGRectUnion`, `CGContextFillRect`, ...), Apple's data layout (LP64, `double` CGFloat), real CoreFoundation objects when built with `-DPCG_USE_CF` (so `CFRetain`, `CFRelease`, `CFGetTypeID`, `CFEqual` work on them).

| file | what | functions |
|---|---|---|
| `CGGeometry.c` | CGPoint, CGSize, CGRect (all the `CGRect*` functions, the null/infinite rects) | 24 + 5 data symbols |
| `CGAffineTransform.c` | the 16 functions of CGAffineTransform.h except the macOS 13 decomposition pair | 14 |
| `CGColorSpace.c`, `CGColor.c`, `CGColorConvert.c`, `CGColorProfile.c` | device and named spaces, matching between them, ICC / calibrated / Lab / indexed spaces, CGColor | - |
| `CGPDFFilter.c`, `CGPDFParse.c`, `CGPDFDocument.c`, `CGPDFScanner.c`, `CGPDFDraw.c`, `CGPDFContext.c` | reading, drawing and writing PDF | - |
| `CGPattern.c` | patterns and pattern colour spaces | - |
| `CGFont.c`, `CGText.c`, `CGPDFText.c` | fonts (read by HarfBuzz, `upstream/harfbuzz`), glyph drawing, text of PDF pages | - |
| `CGPath.c` | CGPath and CGMutablePath: move/line/quad/curve/close, rect, ellipse, rounded rect, arc, lines, add path, bounding boxes, apply | 26 (of 46) |
| `CGBitmapContext.c` | 8 bits per component bitmap contexts (RGB premultiplied/skip, first/last, 32 little/big; gray), `FillRect`, `ClearRect`, `ClipToRect` (rectangular clips), CTM calls, gstate stack, alpha, copy blend, current path (`BeginPath`, `MoveToPoint`, `AddLineToPoint`, curves, `AddRect`, `AddEllipseInRect`, `AddArc`, `AddPath`, `ClosePath`) and `FillPath`/`EOFillPath`/`FillEllipseInRect` with an exact-area rasteriser, and stroking (`StrokePath`, `StrokeRect`, `StrokeEllipseInRect`, line width, cap, join, miter limit, stroke colours) | 47 (7 of 13 bitmap, 40 of 127 CGContext functions) |

Not in the slice: non-uniform scales in strokes, displays, CMYK colour conversion without the Mac profile, 16-bit and float bitmaps.  `tools/inventory.py` prints the exact list per header on a Mac (artifact `inventory.txt` of the CI run).

## How it is tested against Apple (`test/slice_test.c`, `tools/cmp.py`)
One program, 4,700 lines of output (hex floats, pixel bytes, path elements).  `.github/workflows/cg-diff.yml` on a macOS runner:
1. builds it against **Apple's** CoreGraphics and runs it (`apple.txt`);
2. builds it against **ours** (static, real CF objects) and runs it (`ours.txt`);
3. builds ours as a dylib that replaces Apple's functions with `__DATA,__interpose` and runs the Apple-linked program under `DYLD_INSERT_LIBRARIES` (`interposed.txt`); the run is only accepted when the library's call counter (`pcg_calls`) is found with `dlsym`, which proves the override loaded (OVERRIDE ours-loaded calls=34k);
4. `cmp.py` diffs and prints per group how many lines are equal.
`make build/test_ours` runs the same program with no CoreFoundation on Linux/FreeBSD (ubuntu job; FreeBSD 14.5 VM checked by hand).

### Result (2026-12-15, macos-latest arm64, run of the last commit)
**6,187 of 6,695 lines identical (92.4 %); 6,350 (94.8 %) within 1e-12 relative.**  Static and interposed give the same numbers.  The same program built on the FreeBSD 14.5 VM (x86_64, no CoreFoundation) gives the same pixel results as the Mac runner.  Fully equal groups: geometry (all rect/point/size functions incl. null, infinite, negative sizes), affine transform (concat, translate, scale, rotate, invert, apply: bit for bit, including the fused multiply-add Apple's arm64 code uses), colour and colour space API (names, models, equality, retain counts, CF type ids), bitmap byte order and row alignment (32 bytes), source-over blending at 8 bits (572 of 572 colour/alpha pixels), rectangle coverage (1,200+ pixels of fractional rectangles and boxes), clip, clear, CTM, gstate, gray conversion, polygon fills (triangles, quads, thin lines, even-odd rectangles), straight axis-aligned strokes, ellipse and rectangle path elements, path element sequences, bounding boxes of lone rects/ellipses, the miter-limit switch points (same limit flips bevel to miter as Apple's for 7 apex angles).

Known differences (each is a group in `cmp-*.txt`, nothing hidden):
* strokes: 116 of 160 pixel rows equal (straight axis-aligned lines, simple joins, caps exact); the diagonal line, thin lines (width 0.3), curves and a closed path differ by a few units, up to 117 where our pieces overlap at a sharp join (the outline is made of overlapping pieces, Apple's is one polygon); dashes are missing;
* path fills with curves: 11 of 96 rows differ by 1 to 40 units of 255; Apple's curve flattening is not known (a recursive halving at 0.06 pixel reproduces 2 of 5 shapes exactly); self-overlapping polygons (pentagram, non-zero rule) differ where the winding is 2;
* `CGPathGetPathBoundingBox` of curves: Apple's value is 2^-44 off the exact extremum (it does not solve the cubic exactly), ours is exact;
* rounded rect and arc points: Apple's construction carries ~1e-16 noise (e.g. 1e-54 instead of 0); same structure and count (rrect 25/26, arc counts 26/26), numbers equal only within 1e-12 for part of them;
* Generic RGB / sRGB colours drawn into a DeviceRGB bitmap: Apple converts through colour management (red `ff0000` becomes `ff2600`), ours copies components (6 of 8 pixels differ);
* 16-bit-per-component bitmap contexts: Apple creates them, ours returns NULL;
* `CGAffineTransformDecompose` / `MakeWithComponents` left out: the first fit did not match and a wrong function is worse than none.

## Taking Apple's place
* Verified: on a macOS runner (SIP on) a program linked against Apple's CoreGraphics ran with ours interposed and printed the same output (above).
* Not done: replacing the cached CoreGraphics system-wide on the Mac VM or on pearOS.  The Mac VM was held by another run (`/tmp/macvm.lock`) and had 5 GB free, below the 10 GB rule.  The slice is a small part of CoreGraphics (18 % of the functions; no text, images or PDF), so the original stays in place; the interposer is the safe way to try it on a program that uses only these calls.

## Upstream sources (starting point)
`upstream/` holds unmodified source of other open projects (see [PROVENANCE.md](PROVENANCE.md): origin, commit, licence), taken so that this repository starts from working code instead of from nothing.  Our own work goes beside it, not inside it.
The survey of the projects these come from: https://github.com/pearOS-bsd/docs/blob/main/development/EXISTING-PROJECTS.md

Round 4: linear gradients now follow Apple's lookup-table sampling (K = 16 * ceil((L + 2) / 16) - 2 cells, colour at the cell centre), the vertical-axis dither columns, the dither origin and the context alpha rule; every gradient probe is equal to Apple's x86_64 output except 8 pixels at cell boundaries; 21,162 of 22,243 output lines identical overall (95.1 %).  Radial: geometry implemented, fit pending (probe `gradprobe6`).
