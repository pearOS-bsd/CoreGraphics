# Provenance — what was taken from other projects

Everything under `upstream/` is unmodified source of other open projects, copied for study and as the starting point of our implementation.  Each folder keeps the licence files it came with.  Our own changes are made outside `upstream/` (or marked in the file).  Sources only: binary files and files over 1 MB were left out.

| folder | origin | commit | licence | files |
|---|---|---|---|---|
| `upstream/ravynos-CoreGraphics` | ravynsoft/ravynos Frameworks/CoreGraphics | `60aa4ff4` | MIT (Cocotron) | 63 (329 KB) |
| `upstream/ravynos-Onyx2D` | ravynsoft/ravynos Frameworks/Onyx2D | `60aa4ff4` | MIT (Cocotron Onyx2D; bundled codecs keep their own notices) | 1032 (19438 KB) |
| `upstream/harfbuzz` | harfbuzz/harfbuzz release 15.2.0 (copied from pearOS-bsd/CoreText): library sources only, unmodified; reads fonts and glyph outlines for CGFont | | MIT ("Old MIT", `COPYING`) | 498 |
| `upstream/swift-overlay` | swiftlang/swift `stdlib/public/Darwin/CoreGraphics/CoreGraphics.swift`, tag swift-5.3.3-RELEASE, the last published CoreGraphics overlay | `a51d2fef` | Apache-2.0 with Runtime Library Exception (`LICENSE.txt`) | 2 |
| `upstream/clipper` | ClipperLib 6.4.2 (Angus Johnson), `libpolyclipping_6.4.2.orig.tar.bz2` from deb.debian.org (sha256 `69a2fadc3c0b6c06...`): `clipper.cpp`, `clipper.hpp`, `License.txt` | release 6.4.2 | Boost Software License 1.0 | 3 |

`src/clipper/clipper.{cpp,hpp}` are the adapted copies of the ClipperLib files (line ends changed to LF, changes named at
the top of each): the point metadata is two (subpath, position) pairs, `SetZ` always calls the callback, and a repeated
or removed duplicate point hands its metadata on.  All three are what macOS's build of the library does.

`src/swift/CoreGraphics.swift` is the adapted copy of that overlay (header kept, changes marked "Modified for pearOS").
`src/swift/Region.swift`, `PDF.swift` and the additions in `CoreGraphics.swift` are ours, written from the export names of
macOS 26.7.2, its public Swift interface (declarations only) and the behaviour observed with `test/swift`.  No file of
Apple's is in this repository.
