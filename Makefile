# Single entry point for configure, build, test, and GPU/owner runs.
# Usage:
#   make            # configure + build Release
#   make test       # unit tests
#   make headless   # lavapipe/offscreen render + golden compare
#   make ci         # tests + headless (what GitHub Actions runs)
#   make gpu-all    # owner GPU validation (needs a real Vulkan GPU)
#   make clean

BUILD_DIR ?= build
CMAKE_BUILD_TYPE ?= Release
JOBS ?= $(shell nproc 2>/dev/null || sysctl -n hw.ncpu 2>/dev/null || echo 4)
GENERATOR ?= Ninja

.PHONY: all configure build test headless ci gpu-all assets clean format

all: build

configure:
	cmake -S . -B $(BUILD_DIR) -G $(GENERATOR) -DCMAKE_BUILD_TYPE=$(CMAKE_BUILD_TYPE)

build: configure
	cmake --build $(BUILD_DIR) -j $(JOBS)

test: build
	ctest --test-dir $(BUILD_DIR) --output-on-failure

headless: build
	./scripts/run_headless.sh $(BUILD_DIR)

ci: test headless

gpu-all:
	./scripts/run_gpu.sh

assets:
	./scripts/download_assets.sh

clean:
	rm -rf $(BUILD_DIR)
