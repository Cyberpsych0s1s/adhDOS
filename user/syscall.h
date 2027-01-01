#ifndef USER_SYSCALL_H
#define USER_SYSCALL_H

#include <kernel/syscall.h>
#include <stddef.h>
#include <errno.h>

static inline int raw_syscall(int number, int fd, const void *buf, size_t count) {
    int result;
    asm volatile("int $0x80"
                 : "=a"(result)
                 : "a"(number), "b"(fd), "c"(buf), "d"(count)
                 : "memory", "cc");
    return result;
}

static inline int syscall(int number, int arg, const void *buf, size_t count) {
    int result = raw_syscall(number, arg, buf, count);
    if (result >= 0) return result;
    errno = -result;
    return -1;
}

static inline int read(int fd, void *buf, size_t count) {
    return syscall(SYSCALL_READ, fd, buf, count);
}

static inline int write(int fd, const void *buf, size_t count) {
    return syscall(SYSCALL_WRITE, fd, buf, count);
}

static inline _Noreturn void exit(int status) {
    syscall(SYSCALL_EXIT, status, NULL, 0);
    __builtin_unreachable();
}

#endif
