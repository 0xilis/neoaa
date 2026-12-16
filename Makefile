buildDir = build
OS := $(shell if [ -n "$$OS" ]; then echo "$$OS"; else uname; fi)
CFLAGS += -Os -Isrc/lib/libNeoAppleArchive -Isrc/lib/build/lzfse/include -I/opt/homebrew/opt/openssl@3/include
LDFLAGS += -Lbuild/usr/lib -Lsrc/lib/build/lzfse/lib -Lsrc/lib/build/libzbitmap/lib -L/opt/homebrew/opt/openssl@3/lib -lNeoAppleArchive -llzfse -lzbitmap -lz -llzma
ifeq ($(OS),Darwin) 
  CC ?= clang
else
  CC ?= gcc
endif

EXCLUDE_AEA_SUPPORT ?= 0
ifeq ($(EXCLUDE_AEA_SUPPORT),1)
CFLAGS += -DEXCLUDE_AEA_SUPPORT
else
LDFLAGS += -lssl -lcrypto
endif

ifeq ($(OS),Windows_NT)
MANIFEST_OBJ = $(buildDir)/neoaa-manifest.o
RESOURCE_COMPILER = windres
else
MANIFEST_OBJ = 
endif

DEBUG ?= 0

ifeq ($(DEBUG),1)
ifeq ($(OS),Windows_NT) 
  # AddressSanitizer not available on Windows under ucrt64
else
  CFLAGS += -fsanitize=address -g -DDEBUG=1
  LDFLAGS += -fsanitize=address
  LNAACFLAGS += DEBUG=1
endif
endif

LZFSE_DIR = src/lib/libNeoAppleArchive/compression/lzfse
BUILD_LZFSE_DIR = ../../../build/lzfse

NEOAPPLEARCHIVE_DIR = src/lib

output: $(buildDir) $(MANIFEST_OBJ)
	@ # Check if libNeoAppleArchive exists
	@ if [ ! -f "src/lib/Makefile" ]; then \
		echo "libNeoAppleArchive is missing! (did you fetch the git submodule?)"; \
		exit 1; \
	fi
	@ # Build libNeoAppleArchive submodule
	@echo "building libNeoAppleArchive..."

	$(MAKE) -C $(NEOAPPLEARCHIVE_DIR) $(LNAACFLAGS) EXCLUDE_AEA_SUPPORT=$(EXCLUDE_AEA_SUPPORT)
	@mv src/lib/build/usr/lib/libNeoAppleArchive.a build/usr/lib/libNeoAppleArchive.a

	@ # Build neoaa CLI tool
	@echo "building neoaa..."

	@$(CC) $(MANIFEST_OBJ) src/cli/*.c $(LDFLAGS) -o build/usr/bin/neoaa $(CFLAGS)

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