#pragma once
#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>

void arch_init(void);
void arch_enable_devices(void);
void arch_interrupts(bool enabled);
void arch_idle(void);
void arch_yield(void);
void arch_set_kernel_stack(uintptr_t top);
struct task_struct;
void arch_prepare_task(struct task_struct *task, uintptr_t entry);
bool arch_user_buffer(const void *buf, size_t count, bool writable);
int arch_reboot(void);
int arch_shutdown(void);
_Noreturn void arch_debug_fault(void);
uint32_t timer_get_ticks(void);
uint32_t timer_uptime_seconds(void);
void timer_start_reveal(void);
