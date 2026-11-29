buildDir = build
CC = clang
CFLAGS += -Os -Isrc/lib/libNeoAppleArchive -Isrc/lib/build/lzfse/include -I/opt/homebrew/opt/openssl@3/include

ifeq ($(OS),Windows_NT)
MANIFEST_OBJ = $(buildDir)/neoaa-manifest.o
RESOURCE_COMPILER = windres
else
MANIFEST_OBJ = 
endif

LZFSE_DIR = src/lib/libNeoAppleArchive/compression/lzfse
BUILD_LZFSE_DIR = ../../../build/lzfse

NEOAPPLEARCHIVE_DIR = src/lib

output: $(buildDir) $(MANIFEST_OBJ)
	@ # Build libNeoAppleArchive submodule
	@echo "building libNeoAppleArchive..."

	$(MAKE) -C $(NEOAPPLEARCHIVE_DIR)
	@mv src/lib/build/usr/lib/libNeoAppleArchive.a build/usr/lib/libNeoAppleArchive.a

	@ # Build neoaa CLI tool
	@echo "building neoaa..."
	@$(CC) $(MANIFEST_OBJ) src/cli/*.c -Lbuild/usr/lib -Lsrc/lib/build/lzfse/lib -Lsrc/lib/build/libzbitmap/lib -o build/usr/bin/neoaa -lNeoAppleArchive -llzfse -lzbitmap -lz -llzma -lssl -lcrypto $(CFLAGS) -L/opt/homebrew/opt/openssl@3/lib

$(buildDir):
	@echo "Creating Build Directory"
	mkdir -p build/usr/lib
	mkdir -p build/usr/bin
	mkdir -p build/obj

ifeq ($(OS),Windows_NT)
$(buildDir)/neoaa-manifest.o: src/cli/neoaa.rc src/cli/neoaa.manifest
	$(RESOURCE_COMPILER) src/cli/neoaa.rc -O coff -o $@
endif

.PHONY: output