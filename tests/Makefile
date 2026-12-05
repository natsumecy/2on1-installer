# Host tests (macOS). The default SDK's libSystem.tbd breaks ld here, so pin an SDK that links.
SDK ?= /Library/Developer/CommandLineTools/SDKs/MacOSX26.5.sdk
OUT ?= $(CURDIR)/../build-host
FIX ?=

$(OUT)/host_pipeline: host_pipeline.c ../source/core/*.c ../source/core/*.h
	mkdir -p $(OUT)
	xcrun clang -O2 -Wall -isysroot $(SDK) -o $@ host_pipeline.c ../source/core/*.c

test: $(OUT)/host_pipeline
	$(OUT)/host_pipeline $(FIX)
