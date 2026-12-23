# Makefile for MiFutbolC
# ---------------------
# Supports both debug and release builds (Linux/macOS/Windows via MinGW)

CC ?= gcc
BUILD_TYPE ?= Release
ENABLE_NATIVE ?= 0

ifeq ($(BUILD_TYPE),Debug)
  CFLAGS ?= -Wall -g -O0 -std=c23
else
  CFLAGS ?= -Wall -O2 -std=c23
  ifeq ($(ENABLE_NATIVE),1)
    CFLAGS += -march=native
  endif
endif

CFLAGS += -I. -include compat_port.h
CFLAGS += -fomit-frame-pointer
CFLAGS += -Wno-unused-parameter

# Platform-specific LDFLAGS
ifeq ($(OS),Windows_NT)
  LDFLAGS ?= -lm -lbcrypt -lcomdlg32 -lshell32
else
  LDFLAGS ?= -lm -lpthread -ldl
endif

# Auto-discover all .c files in the project root so new files are picked up
# automatically (e.g. export_common.c, undo.c, backup.c, filtros.c, etc.).
# sqlite3_exports.c is only for CMake: linked here it would define sqlite3_version twice.
SRC = $(filter-out sqlite3_exports.c, $(wildcard *.c))

OUT = MiFutbolC

.PHONY: all clean run

all: $(OUT)

$(OUT): $(SRC)
	$(CC) $(CFLAGS) $(SRC) $(LDFLAGS) -o $(OUT)
	cp -rn langs . 2>/dev/null; true

run: $(OUT)
	./$(OUT)

clean:
	rm -f $(OUT)
