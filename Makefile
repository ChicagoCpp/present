# Convenience targets for Linux and macOS. This is NOT the build system: CMake
# is (see CMakeLists.txt), and every target below is a thin wrapper around a
# CMake preset from CMakePresets.json. On Windows, use VS Code (F5) or run the
# same cmake/ctest commands from a "Developer PowerShell for VS".
#
#   make help        list targets

.DEFAULT_GOAL := help
.PHONY: help deps deps-install configure build build-debug build-release build-optimized \
        test test-release test-optimized run run-debug run-release run-optimized clean distclean format \
        format-check check-clang-format

PYTHON ?= python3
BUILD  := build
APP    := present

# Fall back to CMake/Ninja from `make deps-install` (.venv) only when they aren't
# installed system-wide, so make and VS Code use the same CMake on a build tree.
ifeq ($(shell command -v cmake),)
ifneq ($(wildcard .venv/bin/cmake),)
export PATH := $(CURDIR)/.venv/bin:$(PATH)
endif
endif

ifeq ($(shell uname -s),Darwin)
app_path  = $(BUILD)/$(1)/bin/$(APP).app/Contents/MacOS/$(APP)
DEBUGGER ?= lldb --
else
app_path  = $(BUILD)/$(1)/bin/$(APP)
DEBUGGER ?= gdb --args
endif

# Configure a preset only when needed. build.ninja exists only after a
# *successful* configure; local.cmake (Qt location) changing forces a redo.
$(BUILD)/%/build.ninja: CMakeLists.txt CMakePresets.json $(wildcard local.cmake)
	cmake --preset $*

help: ## Show this help
	@echo "Usage: make <target>"
	@echo
	@grep -hE '^[a-zA-Z_-]+:.*## ' $(MAKEFILE_LIST) | \
		awk 'BEGIN {FS = ":.*## "}; {printf "  \033[36m%-14s\033[0m %s\n", $$1, $$2}'
	@echo
	@echo "First time? Run 'make deps' and follow its instructions."

deps: ## Check build dependencies and explain how to install missing ones
	$(PYTHON) scripts/setup_deps.py

deps-install: ## Download Qt (and CMake + Ninja) into user/project dirs; no sudo
	$(PYTHON) scripts/setup_deps.py --install --with-build-tools

configure: $(BUILD)/debug/build.ninja ## Configure the debug build

build: build-debug ## Alias for build-debug

build-debug: $(BUILD)/debug/build.ninja ## Build with debug info, no optimisation
	cmake --build --preset debug

build-release: $(BUILD)/release/build.ninja ## Build optimised (RelWithDebInfo)
	cmake --build --preset release

test: build-debug ## Build and run all unit tests (debug)
	ctest --preset debug

test-release: build-release ## Build and run all unit tests (release)
	ctest --preset release

run: build-debug ## Build and run the app (debug)
	$(call app_path,debug)

run-debug: build-debug ## Build and launch the app under gdb (Linux) / lldb (macOS)
	$(DEBUGGER) $(call app_path,debug)

run-release: build-release ## Build and run the app (release)
	$(call app_path,release)

build-optimized: $(BUILD)/optimized/build.ninja ## Build fully optimised (Release + LTO), for giving talks
	cmake --build --preset optimized

test-optimized: build-optimized ## Build and run all unit tests (optimized)
	ctest --preset optimized

run-optimized: build-optimized ## Build and run the app (optimized)
	$(call app_path,optimized)

clean: ## Delete all build trees
	rm -rf $(BUILD)

distclean: clean ## Also delete .venv and local.cmake (does not touch ~/Qt)
	rm -rf .venv local.cmake

CLANG_FORMAT ?= clang-format
FORMAT_FILES = find src tests \( -name '*.cpp' -o -name '*.h' \) -print0

check-clang-format:
	@command -v $(CLANG_FORMAT) >/dev/null || { echo "clang-format >= 18 not found (apt/brew install clang-format, or: pip install clang-format)"; exit 1; }

format: check-clang-format ## Format all C++ sources with clang-format (>= 18)
	$(FORMAT_FILES) | xargs -0 $(CLANG_FORMAT) -i

format-check: check-clang-format ## Fail if any C++ source is not clang-formatted
	$(FORMAT_FILES) | xargs -0 $(CLANG_FORMAT) --dry-run --Werror
