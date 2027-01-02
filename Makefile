# Makefile for PCDServerStatus
#
# Windows front end (MinGW-w64) and Linux front end (GTK 3) share the code in core/.
#
# Usage (from an MSYS2 "MINGW64" or "UCRT64" shell, in the folder with this file):
#
#   make            build PCDServerStatus.exe (optimized)
#   make debug      clean, then build with debug symbols and extra warnings
#   make test       build and run the unit tests (tests/test_logic.cpp)
#   make chm        build the Windows help file build/chm/html/PCDServerStatus.chm (needs HTML Help Workshop)
#   make docs       generate Doxygen HTML documentation into docs/ (README.md is the main page)
#   make guide      regenerate doc/users-guide.html from doc/users-guide.md (needs pandoc)
#   make clean      remove the executables and the build folders
#   make distclean  clean, and also remove docs/
#   make help       show this list
#
# Linux (GTK 3) front end - native build, needs g++, make, pkg-config and libgtk-3-dev:
#   make linux        build build-linux/pcdserverstatus
#   make test-linux   build and run the unit tests natively (core modules, settings file, start-up)
#   make install      install to $(PREFIX) (default /usr/local; honours DESTDIR)
#   make uninstall    remove what "make install" installed
#   make deb          build a Debian package, build-linux/pcdserverstatus_<version>_<arch>.deb
#
# Needs:  pacman -S mingw-w64-x86_64-gcc make        (and doxygen for "make docs")
#
# Cross-compiling from Linux uses the x86_64-w64-mingw32- tool prefix by
# default.  Override it if yours differs, e.g.:  make CROSS=i686-w64-mingw32-
# To run the tests under Wine:  make test TEST_RUN=wine64

TARGET   := PCDServerStatus
SRC_DIR  := src
CORE_DIR := core
BUILD    := build
OBJDIR   := $(BUILD)/obj
# Windows front end (src/) plus the portable core (core/; the Linux-only files in it compile to nothing on Windows).
SRCS     := $(sort $(wildcard $(SRC_DIR)/*.cpp))
CORE_SRCS:= $(sort $(wildcard $(CORE_DIR)/*.cpp))
OBJS     := $(SRCS:$(SRC_DIR)/%.cpp=$(OBJDIR)/%.o) $(CORE_SRCS:$(CORE_DIR)/%.cpp=$(OBJDIR)/core_%.o)
DEPS     := $(OBJS:.o=.d)
RC       := res/$(TARGET).rc
ICO      := res/$(TARGET).ico
RESOBJ   := $(OBJDIR)/$(TARGET)_res.o
EXE      := $(BUILD)/$(TARGET).exe

# Unit tests: the pure modules (no UI, no global state) plus the test program.
TEST_SRC := tests/test_logic.cpp $(CORE_DIR)/address.cpp $(CORE_DIR)/timefmt.cpp $(CORE_DIR)/cmdline.cpp $(CORE_DIR)/placement.cpp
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
.PHONY: all debug test docs chm guide clean distclean help linux test-linux install uninstall deb

all: $(EXE)

# The executable: every module plus the compiled resource (icon).
$(EXE): $(OBJS) $(RESOBJ)
	$(CXX) $(OBJS) $(RESOBJ) -o $@ $(LDFLAGS) $(LDLIBS)

# Each module is compiled separately; -MMD writes header dependencies (.d files)
# so a changed header rebuilds exactly the modules that include it.
$(OBJDIR)/%.o: $(SRC_DIR)/%.cpp | $(OBJDIR)
	$(CXX) $(CXXFLAGS) -I$(CORE_DIR) -I$(SRC_DIR) -MMD -MP -c $< -o $@

$(OBJDIR)/core_%.o: $(CORE_DIR)/%.cpp | $(OBJDIR)
	$(CXX) $(CXXFLAGS) -I$(CORE_DIR) -I$(SRC_DIR) -MMD -MP -c $< -o $@

# The resource script embeds the application icon and the user's guide (doc/users-guide.html).
$(RESOBJ): $(RC) $(ICO) doc/users-guide.html | $(OBJDIR)
	$(WINDRES) -I res $(RC) -O coff -o $@

$(OBJDIR):
	mkdir -p $(OBJDIR)

$(BUILD):
	mkdir -p $(BUILD)

debug:
	$(MAKE) clean
	$(MAKE) all CXXFLAGS="$(DEBUG_CXXFLAGS)"

test: $(TEST_EXE)
	$(TEST_RUN) $(TEST_EXE)

$(TEST_EXE): $(TEST_SRC) $(wildcard $(CORE_DIR)/*.h) | $(BUILD)
	$(CXX) -std=c++17 -O1 -Wall -I$(CORE_DIR) $(TEST_SRC) -o $@ -static -static-libgcc -static-libstdc++

docs:
	mkdir -p $(BUILD)/docs
	@command -v doxygen >/dev/null 2>&1 || { echo "doxygen not found (pacman -S mingw-w64-x86_64-doxygen)"; exit 1; }
	doxygen Doxyfile
	@echo "Documentation written to build/docs/html/index.html"

# The user's guide as one self-contained HTML page (opened by Help > User's Guide).  The generated
# file is committed, so pandoc is only needed when doc/users-guide.md changes.  Run this after editing it.
guide: doc/users-guide.html

doc/users-guide.html: doc/users-guide.md doc/guide.css doc/images/pss_display.png
	@command -v pandoc >/dev/null 2>&1 || { echo "pandoc not found (pacman -S mingw-w64-x86_64-pandoc, or apt install pandoc)"; exit 1; }
	cd doc && pandoc -f gfm -t html5 --standalone --embed-resources --css guide.css \
	    --metadata pagetitle="PCDServerStatus User's Guide" users-guide.md -o users-guide.html
	@echo "Wrote doc/users-guide.html"

# Compiled HTML Help (.chm).  Needs Doxygen and Microsoft HTML Help Workshop (hhc.exe);
# the path to hhc.exe is set by HHC_LOCATION in Doxyfile.chm.
chm:
	mkdir -p $(BUILD)/chm
	@command -v doxygen >/dev/null 2>&1 || { echo "doxygen not found (pacman -S mingw-w64-x86_64-doxygen)"; exit 1; }
	doxygen Doxyfile.chm
	@test -f $(BUILD)/chm/html/PCDServerStatus.chm || { echo "PCDServerStatus.chm was not created (is HHC_LOCATION in Doxyfile.chm correct?)"; exit 1; }
	@echo "Help file written to $(BUILD)/chm/html/PCDServerStatus.chm"

# ------------------------------------------------------------------ Linux (GTK 3) front end
LX_BUILD   ?= build-linux
LX_BIN     := $(LX_BUILD)/pcdserverstatus
LX_CXX     ?= g++
GTK_DIR    := gtk
LX_SRCS    := $(sort $(wildcard $(GTK_DIR)/*.cpp))
LX_OBJDIR  := $(LX_BUILD)/obj
LX_OBJS    := $(LX_SRCS:$(GTK_DIR)/%.cpp=$(LX_OBJDIR)/%.o) $(CORE_SRCS:$(CORE_DIR)/%.cpp=$(LX_OBJDIR)/core_%.o)
LX_DEPS    := $(LX_OBJS:.o=.d)
# LX_EXTRA_CFLAGS / LX_EXTRA_LDFLAGS are extra flags (debian/rules passes the Debian hardening flags).
LX_CFLAGS  = -std=c++17 -O2 -Wall -pthread -I$(CORE_DIR) -I$(GTK_DIR) $(shell pkg-config --cflags gtk+-3.0 2>/dev/null) $(LX_EXTRA_CFLAGS)
LX_LIBS    = $(shell pkg-config --libs gtk+-3.0 2>/dev/null) -pthread $(LX_EXTRA_LDFLAGS)
LX_TEST_SRC:= tests/test_logic.cpp $(addprefix $(CORE_DIR)/,address.cpp timefmt.cpp cmdline.cpp placement.cpp platform.cpp settings.cpp inifile.cpp textconv.cpp startup.cpp)
LX_TEST    := $(LX_BUILD)/test_logic
PREFIX     ?= /usr/local
VERSION    ?= 1.0

linux: $(LX_BIN)

$(LX_BIN): $(LX_OBJS)
	$(LX_CXX) $(LX_OBJS) -o $@ $(LX_LIBS)

$(LX_OBJDIR)/%.o: $(GTK_DIR)/%.cpp | $(LX_OBJDIR)
	$(LX_CXX) $(LX_CFLAGS) -MMD -MP -c $< -o $@

$(LX_OBJDIR)/core_%.o: $(CORE_DIR)/%.cpp | $(LX_OBJDIR)
	$(LX_CXX) $(LX_CFLAGS) -MMD -MP -c $< -o $@

$(LX_OBJDIR):
	mkdir -p $(LX_OBJDIR)

$(LX_BUILD):
	mkdir -p $(LX_BUILD)

test-linux: $(LX_TEST)
	$(LX_TEST)

$(LX_TEST): $(LX_TEST_SRC) $(wildcard $(CORE_DIR)/*.h) | $(LX_BUILD)
	$(LX_CXX) -std=c++17 -O1 -Wall -I$(CORE_DIR) $(LX_TEST_SRC) -o $@

install: linux
	install -Dm755 $(LX_BIN) $(DESTDIR)$(PREFIX)/bin/pcdserverstatus
	install -Dm644 $(GTK_DIR)/pcdserverstatus.desktop $(DESTDIR)$(PREFIX)/share/applications/pcdserverstatus.desktop
	install -Dm644 res/pcdserverstatus.png $(DESTDIR)$(PREFIX)/share/icons/hicolor/256x256/apps/pcdserverstatus.png
	install -Dm644 doc/users-guide.html $(DESTDIR)$(PREFIX)/share/doc/pcdserverstatus/users-guide.html
	install -Dm644 doc/users-guide.md $(DESTDIR)$(PREFIX)/share/doc/pcdserverstatus/users-guide.md
	install -Dm644 LICENSE $(DESTDIR)$(PREFIX)/share/doc/pcdserverstatus/LICENSE

uninstall:
	$(RM) $(DESTDIR)$(PREFIX)/bin/pcdserverstatus
	$(RM) $(DESTDIR)$(PREFIX)/share/applications/pcdserverstatus.desktop
	$(RM) $(DESTDIR)$(PREFIX)/share/icons/hicolor/256x256/apps/pcdserverstatus.png
	$(RM) -r $(DESTDIR)$(PREFIX)/share/doc/pcdserverstatus

# Debian package (Debian, Ubuntu and derivatives such as Xubuntu and Kubuntu).
deb: linux
	@command -v dpkg-deb >/dev/null 2>&1 || { echo "dpkg-deb not found (this target needs a Debian-based system)"; exit 1; }
	$(RM) -r $(LX_BUILD)/deb
	$(MAKE) install PREFIX=/usr DESTDIR=$(abspath $(LX_BUILD))/deb
	mkdir -p $(LX_BUILD)/deb/DEBIAN
	printf 'Package: pcdserverstatus\nVersion: $(VERSION)\nSection: utils\nPriority: optional\nArchitecture: %s\nDepends: libgtk-3-0\nRecommends: iputils-ping\nMaintainer: PCDServerStatus <noreply@example.invalid>\nDescription: Large-format GMT clock with a ping status monitor\n Shows GMT or local time and Mission Elapsed Time in a large font, and\n colors the window background by the result of a periodic ping.\n' "$$(dpkg --print-architecture)" > $(LX_BUILD)/deb/DEBIAN/control
	dpkg-deb --build --root-owner-group $(LX_BUILD)/deb $(LX_BUILD)/pcdserverstatus_$(VERSION)_$$(dpkg --print-architecture).deb
	@echo "Package written to $(LX_BUILD)/"

clean:
	$(RM) $(EXE)
	$(RM) -r $(BUILD) $(LX_BUILD)

distclean: clean
	$(RM) -r docs docs_chm

help:
	@sed -n '3,23p' $(firstword $(MAKEFILE_LIST)) | sed 's/^# \{0,1\}//'

-include $(DEPS) $(LX_DEPS)
