#include <kernel/idt.h>
#include <kernel/keyboard.h>
#include "frame.h"
#include <kernel/log.h>
#include <kernel/process.h>
#include <kernel/sched.h>
#include <kernel/syscall.h>
#include <kernel/tty.h>
#include <stdint.h>
#include <stdio.h>

static const char *exception_messages[] = {"Division By Zero",
                                           "Debug",
                                           "Non Maskable Interrupt",
                                           "Breakpoint",
                                           "Overflow",
                                           "Bound Range Exceeded",
                                           "Invalid Opcode",
                                           "Device Not Available",
                                           "Double Fault",
                                           "Coprocessor Segment Overrun",
                                           "Invalid TSS",
                                           "Segment Not Present",
                                           "Stack-Segment Fault",
                                           "General Protection Fault",
                                           "Page Fault",
                                           "Reserved",
                                           "x87 Floating-Point Exception",
                                           "Alignment Check",
                                           "Machine Check",
                                           "SIMD Floating-Point Exception",
                                           "Virtualization Exception",
                                           "Control Protection Exception",
                                           "Reserved",
                                           "Reserved",
                                           "Reserved",
                                           "Reserved",
                                           "Reserved",
                                           "Reserved",
                                           "Reserved",
                                           "Reserved",
                                           "Reserved",
                                           "Reserved"};

static volatile uint32_t timer_ticks = 0;
enum { REVEAL_RATE = 6 };
static unsigned reveal_phase;
static volatile uint32_t uptime_seconds;
static uint32_t pit_cycles;

uint32_t timer_uptime_seconds(void) { return uptime_seconds; }

static void pit_set_divisor(uint16_t divisor) {
  asm volatile("outb %0, $0x43" :: "a"((uint8_t)0x36));
  asm volatile("outb %0, $0x40" :: "a"((uint8_t)divisor));
  asm volatile("outb %0, $0x40" :: "a"((uint8_t)(divisor >> 8)));
}

void timer_start_reveal(void) {
  terminal_reveal_start();
  if (!reveal_phase) {
    reveal_phase = 1;
    pit_set_divisor(65536 / REVEAL_RATE);
  }
}

void isr_handler(struct registers *regs) {
  if (regs->int_no == 128) {
    if (regs->eax == SYSCALL_YIELD) {
      regs->eax = 0;
      schedule(true);
    } else {
      regs->eax = syscall_dispatch(regs->eax, regs->ebx, (void *)regs->ecx, regs->edx);
    }
    return;
  }

  // A synchronous user fault should only terminate the offending task.
  if ((regs->cs & 3) == 3 && regs->int_no < 32 &&
      regs->int_no != 2 && regs->int_no != 8 && regs->int_no != 18) {
    KERROR("PID %d: %s at 0x%08x\n", process_current()->pid,
           exception_messages[regs->int_no], regs->eip);
    process_exit(128 + regs->int_no);
  }

  if (regs->int_no < 32)
    panic_frame(exception_messages[regs->int_no], regs);
  if (regs->int_no == PANIC_SOFTWARE)
    panic_frame(regs->caller.reason, regs);
}

void irq_handler(struct registers *regs) {
  uint8_t irq_num = regs->int_no - 32;

  if (regs->int_no >= 40) {
    asm volatile("outb %0, %1" : : "a"((uint8_t)0x20), "Nd"((uint16_t)0xA0));
  }
  asm volatile("outb %0, %1" : : "a"((uint8_t)0x20), "Nd"((uint16_t)0x20));

  switch (irq_num) {
  case 0:
    // Count input clocks even while the startup reveal changes IRQ0's rate.
    pit_cycles += reveal_phase ? 65536 / REVEAL_RATE : 65536;
    if (pit_cycles >= 1193182) {
      pit_cycles -= 1193182;
      uptime_seconds++;
    }
    if (reveal_phase) {
      bool active = terminal_reveal_tick();
      if (reveal_phase++ < REVEAL_RATE)
        break;
      reveal_phase = active ? 1 : 0;
      if (!active)
        pit_set_divisor(0);
    }
    timer_ticks++;
    scheduler_tick();
    break;

  case 1:
    keyboard_handle_interrupt();
    break;

  default:
    printf("IRQ %d received\n", irq_num);
    break;
  }
}

uint32_t timer_get_ticks(void) { return timer_ticks; }
