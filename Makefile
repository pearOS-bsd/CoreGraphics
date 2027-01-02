# Build and test the CoreGraphics slice.  BSD-2-Clause.
CC ?= cc
CXX ?= c++
CFLAGS ?= -O1 -g -std=gnu11 -Wall -Wextra
SRC = src/CGGeometry.c src/CGAffineTransform.c src/CGColorSpace.c src/CGColor.c src/CGPath.c src/CGPathBoolean.c src/CGBitmapContext.c src/CGImage.c src/CGGradient.c src/CGEvent.c src/CGFunction.c src/CGShading.c src/CGPathStroke.c src/CGColorConvert.c src/CGColorConversion.c src/CGMisc.c src/CGColorExtra.c src/CGProviderExtra.c src/CGPDFFilter.c src/CGPDFParse.c src/CGPDFDocument.c src/CGPDFScanner.c src/CGPDFDraw.c src/CGPDFContext.c src/CGPattern.c src/CGColorProfile.c src/CGFont.c src/CGFontParser.c src/CGApps.c src/CGText.c src/CGPDFText.c src/CGExtra.c src/CGSPI.c src/CGBlend.c src/CGRegion.c src/pcg_obj.c
OBJS = $(patsubst src/%.c,$(OUT)/%.o,$(SRC))
# on a Mac (or any system with CoreFoundation) the objects are real CF objects
ifeq ($(shell uname),Darwin)
CFLAGS += -DPCG_USE_CF -DPCG_HAVE_CF
CFLIBS = -framework CoreFoundation
TESTLIBS = -framework ColorSync
endif
CFLIBS += -lz
OUT = build
# HarfBuzz (upstream, MIT) reads the fonts; it needs no C++ runtime
HB = upstream/harfbuzz/src
HBFLAGS = -O2 -std=c++17 -fPIC -fno-exceptions -fno-rtti -fno-threadsafe-statics -fvisibility=hidden -DHB_NDEBUG
CFLAGS += -I$(HB)
HBLIBS = -lstdc++ -lm -lpthread
ifeq ($(shell uname),Darwin)
HBLIBS = -lc++
endif
ifeq ($(shell uname),FreeBSD)
HBLIBS = -lc++ -lm -lpthread
endif

all: $(OUT)/libpearCG.a

$(OUT)/harfbuzz.o: $(HB)/harfbuzz-subset.cc Makefile
	mkdir -p $(OUT)
	$(CXX) $(HBFLAGS) -c $< -o $@ # the library with its subsetter, one file

# ClipperLib (Boost licence) behind a C interface, for the CGPath boolean operations
CLIP = $(OUT)/clipper.o $(OUT)/pcg_clip.o
# the metadata of a crossing: fused on arm64 as in Apple's build, not elsewhere
CONTRACT = $(if $(filter arm64 aarch64,$(shell uname -m)),on,off)
CLIPFLAGS = -O2 -std=c++11 -fPIC -ffp-contract=$(CONTRACT) -fvisibility=hidden -Duse_xyz

$(OUT)/clipper.o: src/clipper/clipper.cpp src/clipper/clipper.hpp Makefile
	mkdir -p $(OUT)
	$(CXX) $(CLIPFLAGS) -c $< -o $@

$(OUT)/pcg_clip.o: src/clipper/pcg_clip.cpp src/clipper/pcg_clip.h src/clipper/clipper.hpp Makefile
	mkdir -p $(OUT)
	$(CXX) $(CLIPFLAGS) -c $< -o $@

$(OUT)/%.o: src/%.c src/clipper/pcg_clip.h include/pcg.h include/pcg_decls.h src/pcg_obj.h src/pcg_cs.h src/pcg_image.h src/pcg_fn.h src/pcg_pdf.h src/pcg_pdfcs.h src/pcg_ctx.h src/pcg_consumer.h src/pcg_profile.h src/pcg_font.h src/pcg_pdftext.h
	mkdir -p $(OUT)
	$(CC) $(CFLAGS) -Iinclude -Isrc -c $< -o $@

$(OUT)/libpearCG.a: $(OBJS) $(OUT)/harfbuzz.o $(CLIP)
	ar rcs $@ $(OBJS) $(OUT)/harfbuzz.o $(CLIP)

decls:
	python3 tools/gen-decls.py

# the test program linked against ours (real names; any OS)
$(OUT)/test_ours: $(OUT)/libpearCG.a test/slice_test.c test/more.inc test/pdf.inc test/pattern.inc test/spaces.inc test/text.inc test/extras.inc test/boolean.inc test/pathlines.inc test/spi.inc test/region.inc test/fontspi.inc test/nulls.inc test/nulls.decl.inc test/nulls.c.inc test/blend.inc test/outline.c test/cfhelp.c test/api.h
	$(CC) $(CFLAGS) -D_GNU_SOURCE -Iinclude -Itest test/slice_test.c test/cfhelp.c test/outline.c $(OUT)/libpearCG.a $(CFLIBS) $(TESTLIBS) $(HBLIBS) -o $@

# macOS only: the same source against Apple's CoreGraphics
$(OUT)/test_apple: test/slice_test.c test/more.inc test/pdf.inc test/pattern.inc test/spaces.inc test/text.inc test/extras.inc test/boolean.inc test/pathlines.inc test/spi.inc test/region.inc test/fontspi.inc test/nulls.inc test/nulls.decl.inc test/nulls.c.inc test/blend.inc test/outline.c test/cfhelp.c test/api.h
	mkdir -p $(OUT)
	$(CC) -O1 -std=gnu11 -DPCG_APPLE_TEST -Itest test/slice_test.c test/cfhelp.c test/outline.c -framework CoreGraphics -framework CoreFoundation $(TESTLIBS) -lz -o $@

# macOS only: ours as an interposer over Apple's CoreGraphics
$(OUT)/libpearCG_interpose.dylib: $(SRC) $(OUT)/harfbuzz.o $(CLIP) include/pcg.h include/pcg_decls.h tools/gen-interpose.py
	mkdir -p $(OUT)
	python3 tools/gen-interpose.py include/pcg_decls.h > $(OUT)/interpose.c
	$(CC) -O1 -std=gnu11 -DPCG_PREFIX -DPCG_USE_CF -DPCG_HAVE_CF -Iinclude -Isrc -I$(HB) -dynamiclib -install_name @rpath/libpearCG_interpose.dylib \
	  -o $@ $(SRC) $(OUT)/interpose.c $(OUT)/harfbuzz.o $(CLIP) -framework CoreGraphics -framework CoreFoundation -lz -Wl,-undefined,dynamic_lookup

# macOS only: CoreGraphics.framework under Apple's install name (what pearOS loads with DYLD_FRAMEWORK_PATH)
FW = $(OUT)/fw
FWDIR = $(OUT)/CoreGraphics.framework
# The Swift part (src/swift): macOS keeps CoreGraphics' Swift overlay inside the framework
# (needs the macOS 26 SDK; with an older one the framework is built without it)
SWIFT_TARGET ?= $(shell uname -m)-apple-macosx26.0
SWIFT_OVERLAY := $(shell v=`xcrun --show-sdk-version 2>/dev/null | cut -d. -f1`; [ "$${v:-0}" -ge 26 ] && echo $(OUT)/swift/overlay.o)
SWIFTSRC = src/swift/CoreGraphics.swift src/swift/Additions.swift src/swift/Region.swift src/swift/Members.swift src/swift/Math.swift src/swift/Obsolete.swift
$(OUT)/swift/overlay.o: $(SWIFTSRC) Makefile
	mkdir -p $(OUT)/swift
	xcrun swiftc -target $(SWIFT_TARGET) -module-name CoreGraphics -import-underlying-module -enable-library-evolution -I src/swift/spi \
	  -parse-as-library -wmo -O -module-cache-path $(OUT)/swift/modules -emit-module \
	  -emit-module-path $(OUT)/swift/CoreGraphics.swiftmodule -emit-object -o $@ $(SWIFTSRC)

# the same programs for Apple's library and ours (tools/swift-diff.sh); built against our module, which has the
# unpublished names
$(OUT)/swift/%_test: test/swift/%_test.swift $(OUT)/swift/overlay.o
	xcrun swiftc -target $(SWIFT_TARGET) -I $(OUT)/swift -I src/swift/spi -module-cache-path $(OUT)/swift/modules $< -framework CoreGraphics -o $@

framework: $(OUT)/libpearCG.a $(SWIFT_OVERLAY) tools/framework/gen.py tools/framework/reexports.tsv tools/framework/imports.tsv
	python3 tools/framework/gen.py $(OUT)/libpearCG.a $(FW) $(SWIFT_OVERLAY)
	for f in $(SRC); do $(CC) $(CFLAGS) -D_GNU_SOURCE -include $(FW)/renames.h -Iinclude -Isrc -c $$f -o $(FW)/`basename $$f .c`.o || exit 1; done
	$(CC) -O1 -c $(FW)/stubs.m -o $(FW)/stubs.o
	$(CC) -c $(FW)/stubs.S -o $(FW)/stubs_s.o
	mkdir -p $(FWDIR)/Versions/A/Resources
	rm -f $(FW)/swift_overlay.o
	$(if $(SWIFT_OVERLAY),cp $(SWIFT_OVERLAY) $(FW)/swift_overlay.o)
	$(CC) -dynamiclib -L$(shell xcrun --show-sdk-path)/usr/lib/swift -install_name /System/Library/Frameworks/CoreGraphics.framework/Versions/A/CoreGraphics \
	  -compatibility_version 64.0.0 -current_version 2000.0.0 $(FW)/*.o $(OUT)/harfbuzz.o $(CLIP) \
	  $(CFLIBS) -lobjc $(HBLIBS) $(if $(SWIFT_OVERLAY),$(FW)/swiftCoreFoundation.tbd) $(FW)/SkyLight.tbd -Wl,-reexported_symbols_list,$(FW)/reexport.txt -Wl,-alias_list,$(FW)/alias.txt \
	  -Wl,-unexported_symbol,_pcg* -Wl,-unexported_symbol,_hb_* -o $(FWDIR)/Versions/A/CoreGraphics
	ln -sfh A $(FWDIR)/Versions/Current
	ln -sfh Versions/Current/CoreGraphics $(FWDIR)/CoreGraphics
	ln -sfh Versions/Current/Resources $(FWDIR)/Resources

clean:
	rm -rf $(OUT)
