#ifndef KERNEL_IRQ_H
#define KERNEL_IRQ_H

#include <stdint.h>

static inline void irq_save_disable(uint32_t *flags) {
    asm volatile("pushf; cli; pop %0" : "=r"(*flags) :: "memory");
}

static inline void irq_restore(uint32_t flags) {
    asm volatile("push %0; popf" :: "r"(flags) : "memory", "cc");
}

#endif