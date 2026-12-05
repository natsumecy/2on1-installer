# Host tests (macOS). The default SDK's libSystem.tbd breaks ld here, so pin an SDK that links.
SDK ?= /Library/Developer/CommandLineTools/SDKs/MacOSX26.5.sdk
OUT ?= $(CURDIR)/../build-host
FIX ?=

$(OUT)/host_pipeline: host_pipeline.c ../source/core/*.c ../source/core/*.h
	mkdir -p $(OUT)
	xcrun clang -O2 -Wall -isysroot $(SDK) -o $@ host_pipeline.c ../source/core/*.c -lz

test: $(OUT)/host_pipeline
	$(OUT)/host_pipeline $(FIX)

$(OUT)/host_pack: host_pack.c ../source/core/*.c ../source/core/*.h
	mkdir -p $(OUT)
	xcrun clang -O2 -Wall -isysroot $(SDK) -o $@ host_pack.c ../source/core/*.c -lz

$(OUT)/host_tex: host_tex.c ../source/core/*.c ../source/core/*.h
	mkdir -p $(OUT)
	xcrun clang -O2 -Wall -isysroot $(SDK) -o $@ host_tex.c ../source/core/*.c -lz

$(OUT)/host_install: host_install.c ../source/core/*.c ../source/core/*.h
	mkdir -p $(OUT)
	xcrun clang -O2 -Wall -isysroot $(SDK) -o $@ host_install.c ../source/core/*.c -lz

$(OUT)/host_ui: host_ui.c ../source/ui.c ../source/ui.h ../source/screens.c ../source/screens.h
	@mkdir -p $(OUT)
	xcrun clang -O2 -Wall -isysroot $(SDK) -o $@ host_ui.c ../source/ui.c ../source/screens.c -lz -lm

$(OUT)/host_sound: host_sound.c ../source/core/sound.c ../source/core/sound.h
	@mkdir -p $(OUT)
	xcrun clang -O2 -Wall -isysroot $(SDK) -o $@ host_sound.c ../source/core/sound.c

$(OUT)/host_ns2: host_ns2.c ../source/core/ns2.c ../source/core/ns2.h ../source/core/ns2_need.h ../source/core/sarc.c ../source/core/buf.c
	@mkdir -p $(OUT)
	xcrun clang -O2 -Wall -Wno-unused-function -isysroot $(SDK) -DZSTD_DISABLE_ASM -I../source/third_party/zstd/lib -I../source/third_party/zstd/lib/common -o $@ host_ns2.c ../source/core/ns2.c ../source/core/sarc.c ../source/core/buf.c ../source/third_party/zstd/lib/common/*.c ../source/third_party/zstd/lib/decompress/*.c
