#ifndef _KERNEL_TTY_H
#define _KERNEL_TTY_H

#include <stddef.h>
#include <stdbool.h>

void terminal_initialize (void);
void terminal_cursor(size_t back);
void terminal_panic_mode(void);
void terminal_reveal_start (void);
bool terminal_reveal_tick (void);
void terminal_scroll (void);
void terminal_putchar (char c);
void terminal_write (const char *data, size_t size);
void terminal_writestring (const char *data);

#endif
