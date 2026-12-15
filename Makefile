# Build and test the CoreGraphics slice.  BSD-2-Clause.
CC ?= cc
CFLAGS ?= -O1 -std=gnu11 -Wall -Wextra
SRC = src/CGGeometry.c src/CGAffineTransform.c src/CGBitmapContext.c
OUT = build

all: $(OUT)/libpearCG.a

$(OUT)/libpearCG.a: $(SRC) include/pcg.h include/pcg_decls.h
	mkdir -p $(OUT)
	for f in $(SRC); do $(CC) $(CFLAGS) -Iinclude -c $$f -o $(OUT)/$$(basename $$f .c).o || exit 1; done
	ar rcs $@ $(OUT)/CGGeometry.o $(OUT)/CGAffineTransform.o $(OUT)/CGBitmapContext.o

# the test program linked against ours (real names; any OS)
$(OUT)/test_ours: $(OUT)/libpearCG.a test/slice_test.c test/api.h
	$(CC) $(CFLAGS) -Iinclude -Itest test/slice_test.c $(OUT)/libpearCG.a -lm -o $@

# macOS only: the same source against Apple's CoreGraphics
$(OUT)/test_apple: test/slice_test.c test/api.h
	mkdir -p $(OUT)
	$(CC) -O1 -std=gnu11 -DPCG_APPLE_TEST -Itest test/slice_test.c -framework CoreGraphics -framework CoreFoundation -o $@

# macOS only: ours as an interposer over Apple's CoreGraphics
$(OUT)/libpearCG_interpose.dylib: $(SRC) include/pcg.h include/pcg_decls.h tools/gen-interpose.py
	mkdir -p $(OUT)
	python3 tools/gen-interpose.py include/pcg_decls.h > $(OUT)/interpose.c
	$(CC) -O1 -std=gnu11 -DPCG_PREFIX -Iinclude -dynamiclib -install_name @rpath/libpearCG_interpose.dylib \
	  -o $@ $(SRC) $(OUT)/interpose.c -framework CoreGraphics -Wl,-undefined,dynamic_lookup

clean:
	rm -rf $(OUT)
