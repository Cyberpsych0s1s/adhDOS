OUTPUT_FORMAT(binary)
ENTRY(_start)

SECTIONS {
  errno = 0xFFFFEFFC; /* USER_STACK_TOP - 4, reserved at entry */
  . = 0xC0000000;
  .text : { *(.start) *(.text*) }
  .rodata : { *(.rodata*) }
  .data : { *(.data*) *(.bss*) *(COMMON) }
  ASSERT(SIZEOF(.data) == 0, "User globals must be read-only")
}
