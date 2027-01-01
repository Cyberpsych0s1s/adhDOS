# Freestanding libc linked into the kernel.
include libc/$(ARCHDIR)/make.config
LIBK := $(SYSROOT)/usr/lib/libk.a
LIBK_OBJS := $(addprefix $(OUT)/libc/,$(ARCH_FREEOBJS) \
             stdio/printf.o stdio/putchar.o stdio/puts.o stdlib/abort.o \
             string/memcmp.o string/memcpy.o string/memmove.o string/memset.o \
             string/strlen.o string/strcpy.o)
$(LIBK_OBJS): private LOCAL_FLAGS := -D__is_libc -D__is_libk $(ARCH_CFLAGS) $(ARCH_CPPFLAGS)
$(LIBK_OBJS): libc/Makefile libc/$(ARCHDIR)/make.config
$(LIBK): $(LIBK_OBJS)
	@mkdir -p $(@D)
	$(RM) $@
	$(AR) rcs $@ $^
