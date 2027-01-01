#include <asm_offsets.h>

.section .text

.extern isr_handler
.extern irq_handler

# ISR STUBS (CPU Exceptions 0-31)

# Synthetic frame for kernel_panic(reason, error, file, line, function).
.globl kernel_panic
.type kernel_panic, @function
kernel_panic:
    pushfl
    cli
    push %cs
    pushl 8(%esp)            # return address
    pushl 20(%esp)           # error
    pushl $32                # PANIC_SOFTWARE, IRQs use a separate stub
    jmp isr_common_stub

.globl isr_common_stub
.type isr_common_stub, @function
isr_common_stub:
    pusha
    cld

    mov %ds, %ax
    push %eax
    push %es
    push %fs
    push %gs

    mov $0x10, %ax           # Load kernel data segment
    mov %ax, %ds
    mov %ax, %es
    mov %ax, %fs
    mov %ax, %gs

    push %esp                # Pass pointer to registers struct
    call isr_handler
    add $16, %esp            # argument and diagnostic segment copies

    .extern next_task_ptr
    mov (next_task_ptr), %eax
    test %eax, %eax
    jz .isr_no_switch

    .extern current_task
    mov (current_task), %edx
    test %edx, %edx
    jz .isr_load_next

    mov %esp, TASK_CONTEXT_ESP(%edx)

.isr_load_next:
    mov TASK_CONTEXT_ESP(%eax), %esp

    mov TASK_MM(%eax), %ecx
    test %ecx, %ecx
    jz .isr_skip_cr3

    mov ADDRSPACE_PHYSICAL_ADDR(%ecx), %ecx
    mov %cr3, %edx
    cmp %ecx, %edx
    je .isr_skip_cr3  # Avoid flushing the TLB when the address space is unchanged.

    mov %ecx, %cr3

.isr_skip_cr3:
    mov %eax, (current_task)
    movl $0, (next_task_ptr)

.isr_no_switch:
    pop %ebx
    mov %bx, %ds
    mov %bx, %es
    mov %bx, %fs
    mov %bx, %gs

    popa
    add $8, %esp             # Clean up error code and interrupt number
    iret

.macro ISR_NOERRCODE num
    .globl isr\num
    .type isr\num, @function
    isr\num:
        cli
        push $0              # Push dummy error code
        push $\num
        jmp isr_common_stub
.endm

.macro ISR_ERRCODE num
    .globl isr\num
    .type isr\num, @function
    isr\num:
        cli
        # CPU already pushed error code
        push $\num
        jmp isr_common_stub
.endm

ISR_NOERRCODE 0   # Divide by Zero
ISR_NOERRCODE 1   # Debug
ISR_NOERRCODE 2   # Non-Maskable Interrupt
ISR_NOERRCODE 3   # Breakpoint
ISR_NOERRCODE 4   # Overflow
ISR_NOERRCODE 5   # Bound Range Exceeded
ISR_NOERRCODE 6   # Invalid Opcode
ISR_NOERRCODE 7   # Device Not Available
ISR_ERRCODE   8   # Double Fault
ISR_NOERRCODE 9   # Coprocessor Segment Overrun
ISR_ERRCODE   10  # Invalid TSS
ISR_ERRCODE   11  # Segment Not Present
ISR_ERRCODE   12  # Stack-Segment Fault
ISR_ERRCODE   13  # General Protection Fault
ISR_ERRCODE   14  # Page Fault
ISR_NOERRCODE 15  # Reserved
ISR_NOERRCODE 16  # x87 Floating-Point Exception
ISR_ERRCODE   17  # Alignment Check
ISR_NOERRCODE 18  # Machine Check
ISR_NOERRCODE 19  # SIMD Floating-Point Exception
ISR_NOERRCODE 20  # Virtualization Exception
ISR_ERRCODE   21  # Control Protection Exception
ISR_NOERRCODE 22  # Reserved
ISR_NOERRCODE 23  # Reserved
ISR_NOERRCODE 24  # Reserved
ISR_NOERRCODE 25  # Reserved
ISR_NOERRCODE 26  # Reserved
ISR_NOERRCODE 27  # Reserved
ISR_NOERRCODE 28  # Reserved
ISR_NOERRCODE 29  # Reserved
ISR_NOERRCODE 30  # Reserved
ISR_NOERRCODE 31  # Reserved

# INT 0x80 (128) - System call / Yield interrupt
ISR_NOERRCODE 128

# IRQ STUBS (Hardware Interrupts 32-47)

.globl irq_common_stub
.type irq_common_stub, @function
irq_common_stub:
    pusha
    cld

    mov %ds, %ax
    push %eax
    push %es
    push %fs
    push %gs

    mov $0x10, %ax           # Load kernel data segment
    mov %ax, %ds
    mov %ax, %es
    mov %ax, %fs
    mov %ax, %gs

    push %esp                # Pass pointer to registers struct
    call irq_handler
    add $16, %esp

    .extern next_task_ptr
    mov (next_task_ptr), %eax
    test %eax, %eax
    jz .no_switch

    .extern current_task
    mov (current_task), %edx
    test %edx, %edx
    jz .irq_load_next

    mov %esp, TASK_CONTEXT_ESP(%edx)

.irq_load_next:
    mov TASK_CONTEXT_ESP(%eax), %esp

    mov TASK_MM(%eax), %ecx
    test %ecx, %ecx
    jz .irq_skip_cr3

    mov ADDRSPACE_PHYSICAL_ADDR(%ecx), %ecx
    mov %cr3, %edx
    cmp %ecx, %edx
    je .irq_skip_cr3  # Avoid flushing the TLB when the address space is unchanged.

    mov %ecx, %cr3

.irq_skip_cr3:
    mov %eax, (current_task)
    movl $0, (next_task_ptr)

.no_switch:
    pop %ebx
    mov %bx, %ds
    mov %bx, %es
    mov %bx, %fs
    mov %bx, %gs

    popa
    add $8, %esp             # Clean up error code and IRQ number
    iret

.macro IRQ num, idt_num
    .globl irq\num
    .type irq\num, @function
    irq\num:
        cli
        push $0              # Dummy error code
        push $\idt_num
        jmp irq_common_stub
.endm

IRQ 0, 32    # Timer
IRQ 1, 33    # Keyboard
IRQ 2, 34    # Cascade
IRQ 3, 35    # COM2
IRQ 4, 36    # COM1
IRQ 5, 37    # LPT2
IRQ 6, 38    # Floppy disk
IRQ 7, 39    # LPT1
IRQ 8, 40    # CMOS real-time clock
IRQ 9, 41    # Free for peripherals
IRQ 10, 42   # Free for peripherals
IRQ 11, 43   # Free for peripherals
IRQ 12, 44   # PS/2 Mouse
IRQ 13, 45   # FPU
IRQ 14, 46   # Primary ATA
IRQ 15, 47   # Secondary ATA

.globl idt_flush
.type idt_flush, @function
idt_flush:
    mov 4(%esp), %eax
    lidt (%eax)
    ret
