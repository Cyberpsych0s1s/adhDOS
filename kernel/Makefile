# Included from the root Makefile.
KDIR := $(OUT)/kernel
KERNEL := $(KDIR)/adhDOS.kernel
KERNEL_OBJS := $(addprefix $(KDIR)/,$(KERNEL_ARCH_OBJS) \
               kernel/kernel.o kernel/boot.o kernel/log.o kernel/syscall.o \
               kernel/process.o kernel/scheduler.o)
CRT_START := $(KDIR)/$(ARCHDIR)/boot/crti.o
CRT_END := $(KDIR)/$(ARCHDIR)/boot/crtn.o
KERNEL_OBJS += $(CRT_START) $(CRT_END)
$(KERNEL_OBJS): private LOCAL_FLAGS := -D__is_kernel -I$(KDIR) $(KERNEL_ARCH_CFLAGS) $(KERNEL_ARCH_CPPFLAGS)
$(KERNEL_OBJS): kernel/Makefile kernel/$(ARCHDIR)/make.config

# Execute a native 32-bit helper, keeping its generated header out of the source tree.
$(KDIR)/gen_offsets: kernel/$(ARCHDIR)/gen_offsets.c kernel/Makefile | headers
	@mkdir -p $(@D)
	$(HOSTCC) -m32 -I$(INCLUDE) -MMD -MP -MF $@.d -MT $@ -o $@ $<

$(KDIR)/asm_offsets.h: $(KDIR)/gen_offsets
	$< > $@
$(KDIR)/$(ARCHDIR)/cpu/idt_asm.o: $(KDIR)/asm_offsets.h

LINKER := kernel/$(ARCHDIR)/linker.ld
$(KERNEL): $(KERNEL_OBJS) $(LIBK) $(LINKER)
	$(TARGET_CC) $(COMMON) $(LINK) $(KERNEL_ARCH_LDFLAGS) -T $(LINKER) -o $@ \
	  $(CRT_START) "$$($(TARGET_CC) -print-file-name=crtbegin.o)" \
	  $(filter-out $(CRT_START) $(CRT_END),$(KERNEL_OBJS)) $(LIBK) $(KERNEL_ARCH_LIBS) -lgcc \
	  "$$($(TARGET_CC) -print-file-name=crtend.o)" $(CRT_END)
	grub-file --is-x86-multiboot $@
