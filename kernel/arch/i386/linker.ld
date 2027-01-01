ENTRY(_start)

SECTIONS
{
	. = 1M;

	/* Keep the Multiboot header near the start so GRUB can find it. */
	.text BLOCK(4K) : ALIGN(4K)
	{
		*(.multiboot)
		kernel_text_start = .;
		*(.text .text.*)
		kernel_text_end = .;
	}

	.rodata BLOCK(4K) : ALIGN(4K)
	{
		*(.rodata)
	}

	.data BLOCK(4K) : ALIGN(4K)
	{
		*(.data)
	}

	.bss BLOCK(4K) : ALIGN(4K)
	{
		*(COMMON)
		*(.bss)
	}

	/* Mark the end of the kernel for memory management */
	kernel_end = .;
}
