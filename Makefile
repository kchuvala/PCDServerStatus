# Makefile for PCDServerStatus (MinGW-w64)
#
# Usage (from an MSYS2 "MINGW64" or "UCRT64" shell, in the folder with this file):
#
#   make            build PCDServerStatus.exe (optimized)
#   make debug      clean, then build with debug symbols and extra warnings
#   make test       build and run the unit tests (tests/test_logic.cpp)
#   make chm        build the Windows help file docs/PCDServerStatus.chm (needs HTML Help Workshop)
#   make docs       generate Doxygen HTML documentation into docs/ (README.md is the main page)
#   make clean      remove the executable and the build/ folder
#   make distclean  clean, and also remove docs/
#   make help       show this list
#
# Needs:  pacman -S mingw-w64-x86_64-gcc make        (and doxygen for "make docs")
#
# Cross-compiling from Linux uses the x86_64-w64-mingw32- tool prefix by
# default.  Override it if yours differs, e.g.:  make CROSS=i686-w64-mingw32-
# To run the tests under Wine:  make test TEST_RUN=wine64

TARGET   := PCDServerStatus
SRC_DIR  := src
BUILD    := build
SRCS     := $(sort $(wildcard $(SRC_DIR)/*.cpp))
OBJS     := $(SRCS:$(SRC_DIR)/%.cpp=$(BUILD)/%.o)
DEPS     := $(OBJS:.o=.d)
RC       := res/$(TARGET).rc
ICO      := res/$(TARGET).ico
RESOBJ   := $(BUILD)/$(TARGET)_res.o
EXE      := $(TARGET).exe

# Unit tests: the pure modules (no UI, no global state) plus the test program.
TEST_SRC := tests/test_logic.cpp $(SRC_DIR)/address.cpp $(SRC_DIR)/timefmt.cpp $(SRC_DIR)/cmdline.cpp $(SRC_DIR)/placement.cpp
TEST_EXE := $(BUILD)/test_logic.exe
# Command used to run the test program: empty on Windows, set it (e.g. wine64) when cross-compiling.
TEST_RUN ?=

# Tool prefix: none inside MSYS2/MinGW on Windows, a cross prefix elsewhere.
ifeq ($(OS),Windows_NT)
CROSS    ?=
else
CROSS    ?= x86_64-w64-mingw32-
endif

CXX      = $(CROSS)g++
WINDRES  = $(CROSS)windres

CXXFLAGS ?= -std=c++17 -O2 -Wall
LDFLAGS  ?= -mwindows -static -static-libgcc -static-libstdc++
LDLIBS   := -lcomctl32 -lcomdlg32 -lgdi32 -liphlpapi -lws2_32 -lshell32

DEBUG_CXXFLAGS := -std=c++17 -O0 -g -Wall -Wextra -Wno-unused-parameter -Wno-cast-function-type

.DEFAULT_GOAL := all
.PHONY: all debug test docs chm clean distclean help

all: $(EXE)

# The executable: every module plus the compiled resource (icon).
$(EXE): $(OBJS) $(RESOBJ)
	$(CXX) $(OBJS) $(RESOBJ) -o $@ $(LDFLAGS) $(LDLIBS)

# Each module is compiled separately; -MMD writes header dependencies (.d files)
# so a changed header rebuilds exactly the modules that include it.
$(BUILD)/%.o: $(SRC_DIR)/%.cpp | $(BUILD)
	$(CXX) $(CXXFLAGS) -MMD -MP -c $< -o $@

# The resource script embeds the application icon.
$(RESOBJ): $(RC) $(ICO) | $(BUILD)
	$(WINDRES) -I res $(RC) -O coff -o $@

$(BUILD):
	mkdir -p $(BUILD)

debug:
	$(MAKE) clean
	$(MAKE) all CXXFLAGS="$(DEBUG_CXXFLAGS)"

test: $(TEST_EXE)
	$(TEST_RUN) $(TEST_EXE)

$(TEST_EXE): $(TEST_SRC) $(wildcard $(SRC_DIR)/*.h) | $(BUILD)
	$(CXX) -std=c++17 -O1 -Wall $(TEST_SRC) -o $@ -static -static-libgcc -static-libstdc++

docs:
	@command -v doxygen >/dev/null 2>&1 || { echo "doxygen not found (pacman -S mingw-w64-x86_64-doxygen)"; exit 1; }
	doxygen Doxyfile
	@echo "Documentation written to docs/html/index.html"

# Compiled HTML Help (.chm).  Needs Doxygen and Microsoft HTML Help Workshop (hhc.exe);
# the path to hhc.exe is set by HHC_LOCATION in Doxyfile.chm.
chm:
	@command -v doxygen >/dev/null 2>&1 || { echo "doxygen not found (pacman -S mingw-w64-x86_64-doxygen)"; exit 1; }
	doxygen Doxyfile.chm
	@test -f docs_chm/html/PCDServerStatus.chm || { echo "PCDServerStatus.chm was not created (is HHC_LOCATION in Doxyfile.chm correct?); docs_chm/ kept for inspection"; exit 1; }
	mkdir -p docs
	mv -f docs_chm/html/PCDServerStatus.chm docs/PCDServerStatus.chm
	$(RM) -r docs_chm
	@echo "Help file written to docs/PCDServerStatus.chm"

clean:
	$(RM) $(EXE)
	$(RM) -r $(BUILD)

distclean: clean
	$(RM) -r docs docs_chm

help:
	@sed -n '3,15p' $(firstword $(MAKEFILE_LIST)) | sed 's/^# \{0,1\}//'

-include $(DEPS)
