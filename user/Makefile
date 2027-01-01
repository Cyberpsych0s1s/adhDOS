# The linker script emits the flat boot module directly.
USER_OBJ := $(OUT)/user/adhsh.o
SHELL_BIN := $(OUT)/user/adhSH.bin
$(USER_OBJ): user/Makefile
$(SHELL_BIN): $(USER_OBJ) user/user.ld
	$(TARGET_CC) $(LINK) -T user/user.ld -o $@ $<
