#include "syscall.h"

// Stand-in for adhSH in a disposable self-test image.
__attribute__((section(".start"))) _Noreturn void _start(void) {
    // Only the first session should fault. The restarted session blocks on input.
    char input;
    if (read(0, &input, 1) != 1) exit(1);
    if (raw_syscall(999, 0, NULL, 0) != -ENOSYS ||
        syscall(SYSCALL_PANIC, 0, NULL, 0) != -1 || errno != ENOSYS ||
        read(1, &input, 1) != -1 || errno != EBADF ||
        write(0, &input, 1) != -1 || errno != EBADF ||
        syscall(SYSCALL_KILL, 1, NULL, 0) != -1 || errno != EPERM ||
        syscall(SYSCALL_KILL, 0, NULL, 0) != -1 || errno != EINVAL ||
        syscall(SYSCALL_KILL, 999, NULL, 0) != -1 || errno != ESRCH ||
        write(1, NULL, 0) != 0 || errno != ESRCH)
        exit(3);
    if (write(1, (void *)0x100000, 1) != -1 ||
        write(1, (void *)0xffffefff, 2) != -1 ||
        write(1, (void *)0xffffefff, 0x2000) != -1 ||
        read(0, (void *)0xc0000000, 1) != -1 ||
        syscall(SYSCALL_SYSINFO, 0, (void *)0xc0000000, 0) != -1 ||
        syscall(SYSCALL_NEXT_PROCESS, 0, NULL, 0) != -1 || errno != EFAULT)
        exit(1);
    // An unmapped user address must kill this task while the monitor continues.
    *(volatile unsigned *)0xd0000000 = 1;
    exit(2);
}
