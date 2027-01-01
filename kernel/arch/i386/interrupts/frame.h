#ifndef I386_FRAME_H
#define I386_FRAME_H
#include <stdint.h>

// Saved by isr_common_stub. The user ESP and SS are CPU-pushed only on
// privilege changes. For kernel_panic the same offsets contain the C call frame.
#define PANIC_SOFTWARE 32
struct registers {
  uint32_t gs, fs, es, ds;
  uint32_t edi, esi, ebp, esp, ebx, edx, ecx, eax;
  uint32_t int_no, err_code, eip, cs, eflags;
  union {
    struct { uint32_t esp, ss; } user;
    struct { uint32_t ret; const char *reason; unsigned error; const char *file; unsigned line; const char *function; } caller;
  };
};

_Noreturn void panic_frame(const char *reason, const struct registers *regs);
#endif
