#include "frame.h"
#include <kernel/version.h>
#include <kernel/idt.h>
#include <kernel/memory.h>
#include <kernel/process.h>
#include <kernel/serial.h>
#include <kernel/tty.h>
#include "../../../../user/logo.h"

// All output is written in place. No heap, scrolling, scheduler or timer waits.
enum { WIDTH = 80, HEIGHT = 45, INK = 15, LIME = 10, MUTED = 11, INVERSE = 0x28 };
static volatile uint16_t *const screen = (volatile uint16_t *)0xb8000;
static volatile bool active;
static unsigned seed;
extern char kernel_text_start[], kernel_text_end[];

static unsigned random_word(void) {
  seed ^= seed << 13;
  seed ^= seed >> 17;
  seed ^= seed << 5;
  return seed;
}

static void cell(unsigned x, unsigned y, uint8_t c, unsigned attr) {
  if (x < WIDTH && y < HEIGHT) screen[y * WIDTH + x] = (attr << 8) | c;
}

static unsigned text(unsigned x, unsigned y, unsigned attr, const char *s) {
  while (x < WIDTH && *s) cell(x++, y, *s++, attr);
  return x;
}

static unsigned number(unsigned x, unsigned y, unsigned n, unsigned base, unsigned width) {
  char buf[12];
  char *p = buf + sizeof(buf);
  *--p = 0;
  do {
    *--p = "0123456789ABCDEF"[n % base];
    n /= base;
    if (width) --width;
  } while (n || width);
  return text(x, y, INK, p);
}

static unsigned decimal(unsigned x, unsigned y, unsigned n) {
  return number(x, y, n, 10, 1);
}

static void reg(unsigned x, unsigned y, const char *name, uint32_t value) {
  text(x, y, MUTED, name);
  number(x + 7, y, value, 16, 8);
}

static void band(unsigned y, const char *left, const char *right) {
  for (unsigned i = 0; i < WIDTH; i++) cell(i, y, ' ', INVERSE);
  text(2, y, INVERSE, left);
  text(58, y, INVERSE, right);
}

// Crop the original 80-column startup artwork in glyphs, not UTF-8 bytes.
// Shift a few scan lines and break up the edges with displaced dot patterns.
static void skull(void) {
  const uint8_t *p = (const uint8_t *)logo;
  for (unsigned i = 0; *p; ) {
    if (*p == 27) {
      while (*p && *p++ != 'm') {}
      continue;
    }
    unsigned row = i / WIDTH, col = i++ % WIDTH;
    bool dots = *p == 0xe2;
    unsigned glyph = dots ? ((p[1] & 3) << 6) | (p[2] & 63) : *p;
    p += dots ? 3 : 1;
    if (row < 5 || row > 34) continue;
    int shift = row == 15 ? -3 : row == 16 ? -1 : row == 23 ? 3 : row == 29 ? -2 : 0;
    int x = (int)col - 19 + shift;
    if (x < 1 || x > 40) continue;
    unsigned attr = dots ? (shift ? 4 : 2) : MUTED;
    if (dots && glyph && (random_word() & 31) == 0) {
      glyph ^= random_word() & 255;
      attr = 3;
    }
    cell(x, row - 3, glyph, attr);
  }
}

static void trace(const struct registers *r, const task_t *task) {
  text(2, 40, LIME, "TRACE");
  unsigned x = number(10, 40, r->eip, 16, 8);
  if (!task || !task->kernel_stack || (r->cs & 3)) return;
  uintptr_t low = (uintptr_t)task->kernel_stack;
  uintptr_t top = low + KERNEL_STACK_SIZE;
  uintptr_t fp = r->ebp;
  // Only follow ascending, aligned frame pointers on the faulting kernel stack.
  if ((uintptr_t)r < low || (uintptr_t)r >= top) return;
  for (unsigned i = 0; i < 5; ++i) {
    if ((fp & 3) || fp < (uintptr_t)r || fp > top - 8) break;
    const uintptr_t *frame = (const uintptr_t *)fp;
    uintptr_t ret = frame[1];
    if (ret < (uintptr_t)kernel_text_start || ret >= (uintptr_t)kernel_text_end) break;
    text(x, 40, MUTED, " <- ");
    x = number(x + 4, 40, ret, 16, 8);
    if (frame[0] <= fp) break;
    fp = frame[0];
  }
}

// Mirror readable cells to COM1, with a finite wait for a stalled UART.
static void serial_report(void) {
  for (unsigned y = 0; y < HEIGHT; ++y) {
    unsigned start = y >= 2 && y <= 31 ? 43 : 0;
    unsigned end = WIDTH;
    while (end > start && (uint8_t)screen[y * WIDTH + end - 1] == ' ') end--;
    if (end == start) continue;
    for (unsigned i = start; i <= end; ++i) {
      unsigned tries = 10000;
      while (!serial_transmit_empty(COM1)) if (!--tries) return;
      uint8_t c = i == end ? '\n' : screen[y * WIDTH + i];
      asm volatile("outb %0, %1" :: "a"(c), "d"((uint16_t)COM1));
    }
  }
}

_Noreturn void panic_frame(const char *reason, const struct registers *r) {
  static const char *const lines[] = {
    "I forgot what I was doing.",
    "Task failed successfully.",
    "Have you tried paying attention?",
    "I had a thought. It's gone now.",
    "I'll fix this right after a nap.",
    "This was on my to-do list.",
    "Where was I?",
    "So much for multitasking."
  };
  asm volatile("cli");
  if (active) for (;;) asm volatile("hlt");
  active = true;
  unsigned cr0, cr2, cr3;
  uint16_t ss;
  asm volatile("mov %%cr0,%0; mov %%cr2,%1; mov %%cr3,%2; mov %%ss,%3"
               : "=r"(cr0), "=r"(cr2), "=r"(cr3), "=r"(ss));
  // Latch PIT channel zero for timing variation without changing its rate.
  uint8_t lo, hi;
  asm volatile("outb %0,$0x43" :: "a"((uint8_t)0));
  asm volatile("inb $0x40,%0" : "=a"(lo));
  asm volatile("inb $0x40,%0" : "=a"(hi));
  unsigned seconds = timer_uptime_seconds();
  seed = (lo | (hi << 8)) ^ seconds ^ r->eip ^ 0xad4d05;
  task_t *task = process_current();
  bool user = (r->cs & 3) != 0;
  bool software = r->int_no == PANIC_SOFTWARE;
  unsigned esp = user ? r->user.esp : (uintptr_t)&r->user;
  terminal_panic_mode();
  for (unsigned i = 0; i < WIDTH * HEIGHT; i++) screen[i] = (INK << 8) | ' ';
  band(0, "adhDOS  /  v" ADHDOS_VERSION "                   ACID DEATH", "!!!   KERNEL PANIC");
  text(43, 3, LIME, "K E R N E L   P A N I C");
  text(43, 5, INK, lines[random_word() % (sizeof(lines) / sizeof(*lines))]);
  skull();
  text(43, 8, LIME, software ? "KERNEL STOP" : "EXCEPTION");
  if (!software) {
    text(53, 8, MUTED, "0x");
    number(55, 8, r->int_no, 16, 2);
  }
  // Leave the next line available for longer software stop messages.
  if (text(43, 9, INK, reason) == WIDTH && reason[WIDTH - 43])
    text(43, 10, INK, reason + WIDTH - 43);
  reg(43, 11, "EIP", r->eip);
  reg(62, 11, "ERROR", r->err_code);
  if (software) {
    const char *base = r->caller.file;
    for (const char *p = base; *p; ++p)
      if (*p == '/') base = p + 1;
    unsigned col = text(43, 13, MUTED, base);
    cell(col++, 13, ':', MUTED);
    decimal(col, 13, r->caller.line);
    text(43, 14, INK, r->caller.function);
  }
  if (r->int_no == 14) {
    text(43, 13, MUTED, "FAULT VA");
    number(53, 13, cr2, 16, 8);
    text(43, 14, INK, r->err_code & 1 ? "Protection" : "Not present");
    text(56, 14, INK, r->err_code & 16 ? "Execute" : r->err_code & 2 ? "Write" : "Read");
    text(65, 14, INK, r->err_code & 4 ? "User" : "Kernel");
  }
  text(43, 16, LIME, "CURRENT TASK");
  text(43, 17, INK, task ? task->name : "Boot");
  if (task) {
    text(43, 18, MUTED, "PID");
    decimal(48, 18, task->pid);
    text(55, 18, MUTED, "QUEUE");
    decimal(62, 18, task->queue_level);
  }
  text(43, 20, MUTED, "FAULT MODE");
  text(55, 20, INK, user ? "Ring 3" : "Ring 0");
  text(43, 23, LIME, "SYSTEM");
  text(43, 24, MUTED, "UPTIME");
  unsigned x = number(52, 24, seconds / 3600, 10, 2);
  cell(x++, 24, ':', INK);
  x = number(x, 24, seconds / 60 % 60, 10, 2);
  cell(x++, 24, ':', INK);
  number(x, 24, seconds % 60, 10, 2);
  unsigned total = pmm_get_total_memory() / 1024, free = pmm_get_free_memory() / 1024;
  text(43, 26, MUTED, "USED");
  if (free <= total) {
    x = decimal(52, 26, total - free);
    x = text(x, 26, MUTED, " / ");
    x = decimal(x, 26, total);
    text(x, 26, MUTED, " KiB");
    text(43, 27, MUTED, "FREE");
    x = decimal(52, 27, free);
    text(x, 27, MUTED, " KiB");
  } else text(52, 26, INK, "Unavailable");
  text(43, 30, MUTED, "ARCH     i386   /   32 BIT");
  band(32, "01    CPU SNAPSHOT", "HEX  /  32 BIT");
  const char *names[] = {"EAX","EBX","ECX","EDX","ESI","EDI","EBP","ESP",
                         "EFLAGS","CR0","CR2","CR3"};
  unsigned values[] = {r->eax,r->ebx,r->ecx,r->edx,r->esi,r->edi,r->ebp,esp,
                       r->eflags,cr0,cr2,cr3};
  for (unsigned i = 0; i < 12; i++)
    reg(2 + i % 4 * 20, 34 + i / 4, names[i], values[i]);
  const char *segments[] = {"CS","DS","ES","FS","GS","SS"};
  uint16_t selectors[] = {r->cs,r->ds,r->es,r->fs,r->gs,user ? r->user.ss : ss};
  for (unsigned i = 0; i < 6; i++) {
    text(2 + i * 13, 38, MUTED, segments[i]);
    number(6 + i * 13, 38, selectors[i], 16, 4);
  }
  trace(r, task);
  band(43, "System halted. Reset the machine to restart adhDOS.", "COM1  /  CRASH LOG");
  serial_report();
  for (;;) asm volatile("hlt");
}
