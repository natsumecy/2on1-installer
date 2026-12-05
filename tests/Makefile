# Host tests (macOS). The default SDK's libSystem.tbd breaks ld here, so pin an SDK that links.
SDK ?= /Library/Developer/CommandLineTools/SDKs/MacOSX26.5.sdk
OUT ?= $(CURDIR)/../build-host
FIX ?=

Z := ../source/third_party/zstd/lib
# -ffp-contract=off: no fused multiply-add, so float results match numpy (as in the NRO build)
CC := xcrun clang -O2 -Wall -Wno-unused-function -ffp-contract=off -fno-strict-aliasing -isysroot $(SDK) -DZSTD_DISABLE_ASM -I$(Z) -I$(Z)/common
CORE := ../source/core/*.c ../source/third_party/astc/astc.c $(Z)/common/*.c $(Z)/decompress/*.c
DEPS := ../source/core/*.c ../source/core/*.h

$(OUT)/host_%: host_%.c $(DEPS)
	@mkdir -p $(OUT)
	$(CC) -o $@ $< $(CORE) -lz -lm

test: $(OUT)/host_pipeline
	$(OUT)/host_pipeline $(FIX)

$(OUT)/host_ui: host_ui.c ../source/ui.c ../source/ui.h ../source/screens.c ../source/screens.h
	@mkdir -p $(OUT)
	xcrun clang -O2 -Wall -isysroot $(SDK) -o $@ host_ui.c ../source/ui.c ../source/screens.c -lz -lm
