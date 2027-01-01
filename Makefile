# One dependency graph per profile. All generated paths are relative to the root.
.DEFAULT_GOAL := release
.DELETE_ON_ERROR:
.SUFFIXES:
include config.mk

.PHONY: release debug selftest build headers iso run run-debug test clean rebuild help FORCE
release: iso
debug selftest:
	$(MAKE) MODE=$@ iso

run: iso
	$(QEMU) -m "$(RAM)" -cdrom $(IMAGE) $(QEMU_FLAGS)

run-debug:
	$(MAKE) MODE=debug run

rebuild:
	$(MAKE) clean
	$(MAKE) iso

clean:
	$(RM) -r build

test:
	bash tests/smoke.sh

help:
	@printf '%s\n' \
	  'make [release|iso]   Build build/adhDOS.iso' \
	  'make headers         Stage public headers in the profile sysroot' \
	  'make build           Compile and stage kernel, libk and adhSH' \
	  'make debug|selftest  Build build/adhDOS-{debug,selftest}.iso' \
	  'make run|run-debug   Build and boot QEMU' \
	  'make test            Run isolated QEMU regression tests' \
	  'make clean|rebuild   Remove build/ or clean and build an ISO' \
	  'Options: -j8 ARCH=i386 RAM=256M LOG=info REVEAL=on MODE=release'

# Stage individual headers so compiler-generated dependencies stay incremental.
PUBLIC := $(wildcard libc/include/*.h libc/include/*/*.h kernel/include/kernel/*.h)
HEADERS := $(patsubst libc/include/%,$(INCLUDE)/%,$(filter libc/%,$(PUBLIC))) \
           $(patsubst kernel/include/%,$(INCLUDE)/%,$(filter kernel/%,$(PUBLIC)))
headers: $(HEADERS)
$(INCLUDE)/%: libc/include/%
	@mkdir -p $(@D)
	cp $< $@
$(INCLUDE)/%: kernel/include/%
	@mkdir -p $(@D)
	cp $< $@

# Recompile when effective flags change, without touching an unchanged stamp.
STAMP := $(OUT)/.flags
export BUILD_FLAGS := $(TARGET_CC) $(COMMON) $(PREPROCESS) $(LINK) $(KERNEL_ARCH_CFLAGS)
$(STAMP): FORCE
	@mkdir -p $(@D)
	@printf '%s\n' "$$BUILD_FLAGS" | cmp -s - $@ || printf '%s\n' "$$BUILD_FLAGS" > $@

include libc/Makefile
include kernel/Makefile
include user/Makefile

COMPILED := $(KERNEL_OBJS) $(LIBK_OBJS) $(USER_OBJ)
$(COMPILED): $(STAMP) Makefile config.mk | headers
$(OUT)/%.o: %.c
	@mkdir -p $(@D)
	$(TARGET_CC) $(COMMON) $(PREPROCESS) $(LOCAL_FLAGS) -std=gnu11 -MD -MP -c $< -o $@
$(OUT)/%.o: %.S
	@mkdir -p $(@D)
	$(TARGET_CC) $(COMMON) $(PREPROCESS) $(LOCAL_FLAGS) -MD -MP -c $< -o $@

BOOT := $(SYSROOT)/boot/adhDOS.kernel $(SYSROOT)/boot/adhSH.bin
build: $(BOOT) $(LIBK)
$(SYSROOT)/boot/adhDOS.kernel: $(KERNEL)
	@mkdir -p $(@D)
	cp $< $@
$(SYSROOT)/boot/adhSH.bin: $(SHELL_BIN)
	@mkdir -p $(@D)
	cp $< $@

GRUB_CFG := $(STAGE)/boot/grub/grub.cfg
export ADHDOS_CMDLINE
$(GRUB_CFG): FORCE
	@mkdir -p $(@D)
	@case "$$ADHDOS_CMDLINE" in *[!a-zA-Z0-9_=.,\ -]*) echo 'Invalid character in ADHDOS_CMDLINE' >&2; exit 2;; esac; \
	  if [ "$${#ADHDOS_CMDLINE}" -gt 255 ]; then echo 'Boot options exceed 255 bytes' >&2; exit 2; fi; \
	  printf '%s\n' 'set timeout=0' 'set default=0' 'menuentry "adhDOS" {' \
	    "    multiboot /boot/adhDOS.kernel $$ADHDOS_CMDLINE" \
	    '    module /boot/adhSH.bin' '}' > $@.tmp && \
	  if cmp -s $@.tmp $@; then rm -f $@.tmp; else mv $@.tmp $@; fi

iso: $(IMAGE)
$(IMAGE): $(BOOT) $(GRUB_CFG)
	cp $(BOOT) $(STAGE)/boot/
	grub-mkrescue -o $@ $(STAGE)

-include $(COMPILED:.o=.d) $(OUT)/kernel/gen_offsets.d
