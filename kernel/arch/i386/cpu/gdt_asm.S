#include <kernel/gdt.h>

.section .text
.global gdt_flush
.type gdt_flush, @function

gdt_flush:
    movl 4(%esp), %eax
    lgdt (%eax)

    /* Reload all data segment registers with the Kernel Data Segment selector */
    movw $KERNEL_DATA_SEGMENT, %ax
    movw %ax, %ds
    movw %ax, %es
    movw %ax, %fs
    movw %ax, %gs
    movw %ax, %ss

    /* Perform a far jump to reload the CS register */
    jmp $KERNEL_CODE_SEGMENT, $.flush_cs

.flush_cs:
    ret

.global tss_flush
.type tss_flush, @function

tss_flush:
    movw $TSS_SELECTOR, %ax
    ltr %ax
    ret
