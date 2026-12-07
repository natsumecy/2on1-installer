# Host tests (macOS). The default SDK's libSystem.tbd breaks ld here, so pin an SDK that links.
SDK ?= /Library/Developer/CommandLineTools/SDKs/MacOSX26.5.sdk
OUT ?= $(CURDIR)/../build-host
FIX ?=
APP_VERSION := $(shell sed -n 's/^APP_VERSION[[:space:]]*:=[[:space:]]*//p' ../Makefile)

Z := ../source/third_party/zstd/lib
# -ffp-contract=off: no fused multiply-add, so float results match numpy (as in the NRO build)
FT := ../source/third_party/freetype
FTB := ../source/third_party/ftbuild
FTFLAGS := -I$(FT)/include -I$(FTB) '-DFT_CONFIG_OPTIONS_H="ftoption_2on1.h"' '-DFT_CONFIG_MODULES_H="ftmodule_2on1.h"'
CC := xcrun clang -O2 -Wall -Wno-unused-function -ffp-contract=off -fno-strict-aliasing -isysroot $(SDK) -DZSTD_DISABLE_ASM -I$(Z) -I$(Z)/common $(FTFLAGS)
CORE := ../source/core/*.c ../source/third_party/astc/astc.c $(Z)/common/*.c $(Z)/decompress/*.c
DEPS := ../source/core/*.c ../source/core/*.h

$(OUT)/libft.a: $(FTB)/*.c $(FTB)/*.h
	@mkdir -p $(OUT)/ft
	cd $(OUT)/ft && for f in $(abspath $(FTB))/ft_*.c; do xcrun clang -O2 -w -isysroot $(SDK) $(subst -I$(FT),-I$(abspath $(FT)),$(subst -I$(FTB),-I$(abspath $(FTB)),$(FTFLAGS))) -c $$f || exit 1; done
	rm -f $@ && ar rcs $@ $(OUT)/ft/*.o

$(OUT)/host_%: host_%.c $(DEPS) $(OUT)/libft.a
	@mkdir -p $(OUT)
	$(CC) -o $@ $< $(CORE) $(OUT)/libft.a -lz -lm

test: $(OUT)/host_pipeline
	$(OUT)/host_pipeline $(FIX)

$(OUT)/host_ui: host_ui.c ../source/ui.c ../source/ui.h ../source/screens.c ../source/screens.h ../source/i18n.c ../source/i18n.h
	@mkdir -p $(OUT)
	xcrun clang -O2 -Wall -isysroot $(SDK) '-DAPP_VERSION="$(APP_VERSION)"' -o $@ host_ui.c ../source/ui.c ../source/screens.c ../source/i18n.c -lz -lm
