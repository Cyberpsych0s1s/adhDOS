#ifndef KERNEL_PANIC_H
#define KERNEL_PANIC_H

_Noreturn void kernel_panic(const char *reason, unsigned error,
                            const char *file, unsigned line, const char *function);
#define PANIC_CODE(reason, code) \
    kernel_panic((reason), (code), __FILE__, __LINE__, __func__)
#define PANIC(reason) PANIC_CODE((reason), 0)
// Assertions are active in every build and evaluate the expression once.
#define KASSERT(expr) do { if (!(expr)) PANIC("Assertion failed: " #expr); } while (0)
#endif
