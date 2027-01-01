# Provenance — what was taken from other projects

Everything under `upstream/` is unmodified source of other open projects, copied for study and as the starting point of our implementation.  Each folder keeps the licence files it came with.  Our own changes are made outside `upstream/` (or marked in the file).  Sources only: binary files and files over 1 MB were left out.

| folder | origin | commit | licence | files |
|---|---|---|---|---|
| `upstream/ravynos-CoreGraphics` | ravynsoft/ravynos Frameworks/CoreGraphics | `60aa4ff4` | MIT (Cocotron) | 63 (329 KB) |
| `upstream/ravynos-Onyx2D` | ravynsoft/ravynos Frameworks/Onyx2D | `60aa4ff4` | MIT (Cocotron Onyx2D; bundled codecs keep their own notices) | 1032 (19438 KB) |
| `upstream/harfbuzz` | harfbuzz/harfbuzz release 15.2.0 (copied from pearOS-bsd/CoreText): library sources only, unmodified; reads fonts and glyph outlines for CGFont | | MIT ("Old MIT", `COPYING`) | 498 |
| `upstream/clipper` | ClipperLib 6.4.2 (Angus Johnson), `libpolyclipping_6.4.2.orig.tar.bz2` from deb.debian.org (sha256 `69a2fadc3c0b6c06...`): `clipper.cpp`, `clipper.hpp`, `License.txt` | release 6.4.2 | Boost Software License 1.0 | 3 |

`src/clipper/clipper.{cpp,hpp}` are the adapted copies of the ClipperLib files (line ends changed to LF, changes named at
the top of each): the point metadata is two (subpath, position) pairs, `SetZ` always calls the callback, and a repeated
or removed duplicate point hands its metadata on.  All three are what macOS's build of the library does.
