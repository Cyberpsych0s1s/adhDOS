#include <kernel/log.h>
#include <kernel/irq.h>
#include <kernel/arch.h>
#include <stdio.h>

static enum log_level threshold = LOG_INFO;

void log_set_level(enum log_level level) {
  threshold = level;
}

void klog(enum log_level level, const char *format, ...) {
  static const char *const names[] = {"ERROR", "WARN", "INFO", "DEBUG"};
  if ((unsigned)level > LOG_DEBUG || level > threshold) return;
  uint32_t flags;
  irq_save_disable(&flags);
  printf("[%u %s] ", timer_uptime_seconds(), names[level]);
  va_list args;
  va_start(args, format);
  vprintf(format, args);
  va_end(args);
  irq_restore(flags);
}
