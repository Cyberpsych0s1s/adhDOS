# Toolchain and emulator defaults. Override on the make command line.
ARCH ?= i386
ifneq ($(ARCH),i386)
$(error Unsupported ARCH=$(ARCH). Only i386 is implemented)
endif
CC = gcc
HOSTCC ?= gcc
AR ?= ar
QEMU ?= qemu-system-$(ARCH)
RAM ?= 256M
QEMU_FLAGS ?= -serial stdio -nic none
LOG ?= info
REVEAL ?= on
ADHDOS_CMDLINE ?= log=$(LOG) reveal=$(REVEAL)

MODE ?= release
ifeq ($(MODE),debug)
MODE_FLAGS := -DADHDOS_DEBUG
else ifeq ($(MODE),selftest)
MODE_FLAGS := -DADHDOS_SELFTEST
else ifneq ($(MODE),release)
$(error MODE must be release, debug or selftest)
endif

OUT := build/$(MODE)
SYSROOT := $(OUT)/sysroot
INCLUDE := $(SYSROOT)/usr/include
STAGE := $(OUT)/isodir
IMAGE := build/adhDOS$(if $(filter release,$(MODE)),,-$(MODE)).iso
ARCHDIR := arch/$(ARCH)
include kernel/$(ARCHDIR)/make.config

# Ubuntu defaults to PIE and stack protection. The kernel has no host runtime.
CFLAGS ?= -O2 -g
TARGET_CC := $(CC) -m32 --sysroot=$(SYSROOT)
COMMON := $(CFLAGS) -ffreestanding -Wall -Wextra -fno-pic -fno-pie \
          -fno-stack-protector -fno-asynchronous-unwind-tables
PREPROCESS := -isystem $(INCLUDE) -D_LIBC_LIMITS_H_ $(MODE_FLAGS) $(CPPFLAGS)
LINK := -nostdlib -no-pie -Wl,--build-id=none $(LDFLAGS)
