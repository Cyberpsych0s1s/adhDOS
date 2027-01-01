#ifndef SYSCALL_H
#define SYSCALL_H

#include <stdint.h>
#include <stddef.h>

#define SYSCALL_YIELD  0
#define SYSCALL_EXIT   1
#define SYSCALL_READ   3
#define SYSCALL_WRITE  4
#define SYSCALL_OPEN   5
#define SYSCALL_CLOSE  6
#define SYSCALL_TTY_REVEAL 7
#define SYSCALL_SYSINFO 8
#define SYSCALL_NEXT_PROCESS 9
#define SYSCALL_KILL 10
#define SYSCALL_REBOOT 11
#define SYSCALL_SHUTDOWN 12
#define SYSCALL_PANIC 13

struct system_info {
    uint32_t total_kib, free_kib, uptime_seconds;
};

struct process_info {
    int pid, queue, user;
    char state[8], name[32];
};

#ifdef __is_kernel
int syscall_dispatch(uint32_t number, uint32_t arg, void *buffer, size_t count);
#endif

#endif
