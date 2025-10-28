# Makefile for RPMsg Matrix Multiply Client
#
# SPDX-License-Identifier: BSD-3-Clause
# Copyright (c) 2024 Advanced Micro Devices, Inc. All Rights Reserved.

# Toolchain configuration
CROSS_COMPILE ?=
CC := $(CROSS_COMPILE)gcc
STRIP := $(CROSS_COMPILE)strip

# Target binary
TARGET := rpmsg_matrix_client

# Source files
SRCS := rpmsg_matrix_client.c
OBJS := $(SRCS:.c=.o)

# Compiler flags
CFLAGS := -Wall -Wextra -O2 -std=gnu11
CFLAGS += -D_GNU_SOURCE

# Linker flags
LDFLAGS := -lrt -lpthread

# Debug build option
DEBUG ?= 0
ifeq ($(DEBUG), 1)
    CFLAGS += -g -O0 -DDEBUG
else
    CFLAGS += -DNDEBUG
endif

# PREEMPT_RT specific optimizations
PREEMPT_RT ?= 1
ifeq ($(PREEMPT_RT), 1)
    CFLAGS += -DPREEMPT_RT
endif

# Installation paths
PREFIX ?= /usr/local
BINDIR := $(PREFIX)/bin

.PHONY: all clean install uninstall help

all: $(TARGET)

$(TARGET): $(OBJS)
	@echo "  LD      $@"
	@$(CC) $(OBJS) -o $@ $(LDFLAGS)
ifeq ($(DEBUG), 0)
	@echo "  STRIP   $@"
	@$(STRIP) $@
endif
	@echo "Build complete: $(TARGET)"

%.o: %.c
	@echo "  CC      $<"
	@$(CC) $(CFLAGS) -c $< -o $@

clean:
	@echo "Cleaning..."
	@rm -f $(OBJS) $(TARGET)
	@echo "Clean complete"

install: $(TARGET)
	@echo "Installing $(TARGET) to $(BINDIR)..."
	@install -d $(BINDIR)
	@install -m 755 $(TARGET) $(BINDIR)/
	@echo "Installation complete"

uninstall:
	@echo "Uninstalling $(TARGET) from $(BINDIR)..."
	@rm -f $(BINDIR)/$(TARGET)
	@echo "Uninstall complete"

help:
	@echo "RPMsg Matrix Multiply Client - Build System"
	@echo ""
	@echo "Targets:"
	@echo "  all        - Build the application (default)"
	@echo "  clean      - Remove build artifacts"
	@echo "  install    - Install to PREFIX/bin (default: /usr/local/bin)"
	@echo "  uninstall  - Remove installed binary"
	@echo "  help       - Show this help message"
	@echo ""
	@echo "Variables:"
	@echo "  CROSS_COMPILE - Toolchain prefix (e.g., aarch64-linux-gnu-)"
	@echo "  DEBUG         - Build with debug symbols (0=release, 1=debug)"
	@echo "  PREEMPT_RT    - Enable PREEMPT_RT features (0=disable, 1=enable)"
	@echo "  PREFIX        - Installation prefix (default: /usr/local)"
	@echo ""
	@echo "Examples:"
	@echo "  make                                    # Native build"
	@echo "  make CROSS_COMPILE=aarch64-linux-gnu-   # Cross-compile for ARM64"
	@echo "  make DEBUG=1                            # Debug build"
	@echo "  make install PREFIX=/usr                # Install to /usr/bin"
	@echo "  make clean                              # Clean build artifacts"
