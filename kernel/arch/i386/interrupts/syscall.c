#include <kernel/gdt.h>
#include <kernel/idt.h>
#include <kernel/process.h>
#include <kernel/syscall.h>
#include <kernel/tty.h>
#include <kernel/keyboard.h>
#include <stdio.h>

static int sys_exit(int status) {
  process_exit(status);
  return 0;
}

static int sys_write(int fd, const char *buf, size_t count) {
  if (fd == 1 || fd == 2) {
    for (size_t i = 0; i < count; i++) {
      terminal_putchar(buf[i]);
    }
    return count;
  }
  return -1;
}

static int sys_read(int fd, char *buf, size_t count) {
  if (fd != 0)
    return -1;
  if (count == 0)
    return 0;
  if (buf == NULL)
    return -1;

  // the stack is (currently) the only writable user mapping
  uintptr_t ubuf = (uintptr_t)buf;
  if (ubuf < USER_STACK_BOTTOM || ubuf >= USER_STACK_TOP)
    return -1;
  if (count > USER_STACK_TOP - ubuf)
    return -1;

  size_t bytes_read = 0;
  char ch = keyboard_read_char();
  do {
    buf[bytes_read++] = ch;
  } while (ch != '\n' && bytes_read < count && keyboard_try_read(&ch));
  return (int)bytes_read;
}

int syscall_handler(uint32_t eax, uint32_t ebx, uint32_t ecx, uint32_t edx,
                     uint32_t esi, uint32_t edi) {
  (void)esi;
  (void)edi;

  int ret = -1;

  switch (eax) {
  case SYSCALL_EXIT:
    ret = sys_exit((int)ebx);
    break;
  case SYSCALL_WRITE:
    ret = sys_write((int)ebx, (const char *)ecx, (size_t)edx);
    break;
  case SYSCALL_READ:
    ret = sys_read((int)ebx, (char *)ecx, (size_t)edx);
    break;
  default:
    printf("Unknown syscall: %d\n", eax);
    ret = -1;
    break;
  }

  return ret;
}

void syscall_init(void) {
  printf("Syscall handler ready (INT 0x80, DPL=3)\n");
}
