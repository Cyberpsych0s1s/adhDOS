#include <kernel/arch.h>
#include <kernel/boot.h>
#include <kernel/log.h>
#include <kernel/panic.h>
#include <kernel/process.h>
#include <kernel/keyboard.h>
#include <kernel/tty.h>
#include <kernel/memory.h>
#include <kernel/syscall.h>
#include <errno.h>
#include <string.h>

static int sys_info(struct system_info *out) {
  if (!arch_user_buffer(out, sizeof(*out), true)) return -EFAULT;
  out->total_kib = pmm_get_total_memory() / 1024;
  out->free_kib = pmm_get_free_memory() / 1024;
  out->uptime_seconds = timer_uptime_seconds();
  return 0;
}

// Return the next PID after the cursor, zero at end, or a negative errno.
static int sys_next_process(unsigned after, struct process_info *out) {
  static const char *const states[] = {
    "READY", "SLEEP", "USLEEP", "ZOMBIE", "DEAD"
  };
  if (!arch_user_buffer(out, sizeof(*out), true)) return -EFAULT;
  for (unsigned pid = after; pid < MAX_PROCESSES; ) {
    task_t *task = process_get_by_pid(++pid);
    if (!task) continue;
    out->pid = task->pid;
    out->queue = task->queue_level;
    out->user = task->is_user;
    KASSERT((unsigned)task->state < sizeof(states) / sizeof(states[0]));
    const char *state = task == process_current() ? "RUN" : states[task->state];
    strncpy(out->state, state, sizeof(out->state));
    strncpy(out->name, task->name, sizeof(out->name));
    return task->pid;
  }
  return 0;
}

static int sys_write(int fd, const char *buf, size_t count) {
  if (fd == 1 || fd == 2) {
    if (!arch_user_buffer(buf, count, false)) return -EFAULT;
    terminal_write(buf, count);
    return count;
  }
  return -EBADF;
}

static int sys_read(int fd, char *buf, size_t count) {
  if (fd != 0)
    return -EBADF;
  if (count == 0)
    return 0;
  if (!arch_user_buffer(buf, count, true))
    return -EFAULT;

  size_t bytes_read = 0;
  char ch = keyboard_read_char();
  do {
    buf[bytes_read++] = ch;
  } while (ch != '\n' && bytes_read < count && keyboard_try_read(&ch));
  return (int)bytes_read;
}

int syscall_dispatch(uint32_t number, uint32_t arg, void *buffer, size_t count) {
  switch (number) {
  case SYSCALL_EXIT: process_exit((int)arg);
  case SYSCALL_READ: return sys_read((int)arg, buffer, count);
  case SYSCALL_WRITE: return sys_write((int)arg, buffer, count);
  case SYSCALL_SYSINFO: return sys_info(buffer);
  case SYSCALL_NEXT_PROCESS: return sys_next_process(arg, buffer);
  case SYSCALL_KILL: return process_kill((int)arg);
  case SYSCALL_REBOOT: return arch_reboot();
  case SYSCALL_SHUTDOWN: return arch_shutdown();
  case SYSCALL_TTY_REVEAL:
    if (boot_reveal_enabled()) timer_start_reveal();
    else terminal_putchar('\f');
    return 0;
#ifdef ADHDOS_DEBUG
  case SYSCALL_PANIC:
    if (arg > 1) return -EINVAL;
    KASSERT(arg == 0);
    arch_debug_fault();
#endif
  default: return -ENOSYS;
  }
}
