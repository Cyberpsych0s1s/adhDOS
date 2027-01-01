#include <kernel/arch.h>
#include <kernel/gdt.h>
#include <kernel/idt.h>
#include <kernel/pic.h>
#include <kernel/serial.h>
#include <kernel/tty.h>
#include <kernel/syscall.h>
#include <kernel/process.h>

void arch_init(void) {
  serial_init(COM1, SERIAL_BAUD_115200);
  serial_set_output_port(COM1);
  gdt_init();
  idt_init();
  terminal_initialize();
}

void arch_enable_devices(void) {
  pic_enable_irq(0);
  pic_enable_irq(1);
}

void arch_interrupts(bool enabled) {
  if (enabled) asm volatile("sti" ::: "memory");
  else asm volatile("cli" ::: "memory");
}

void arch_idle(void) { asm volatile("hlt"); }
void arch_yield(void) {
  asm volatile("int $0x80" : : "a"(SYSCALL_YIELD) : "memory", "cc");
}
void arch_set_kernel_stack(uintptr_t top) { tss_set_kernel_stack(top); }

// Match the saved stack consumed by the common interrupt return path.
void arch_prepare_task(task_t *task, uintptr_t entry) {
  uint32_t *sp = (uint32_t *)((char *)task->kernel_stack + KERNEL_STACK_SIZE);
  uint16_t cs = task->is_user ? USER_CODE_SEGMENT : KERNEL_CODE_SEGMENT;
  uint16_t ds = task->is_user ? USER_DATA_SEGMENT : KERNEL_DATA_SEGMENT;
  if (task->is_user) {
    *--sp = ds;
    *--sp = USER_STACK_TOP - sizeof(int); // errno lives above ESP (user.ld)
  }
  *--sp = 0x202;
  *--sp = cs;
  *--sp = entry;
  for (unsigned i = 0; i < 10; i++) *--sp = 0; // error, vector and POPA
  *--sp = ds;
  task->context.esp = (uintptr_t)sp;
  task->context.eip = entry;
  task->context.eflags = 0x202;
  task->context.cs = cs;
  task->context.ds = task->context.ss = ds;
}
