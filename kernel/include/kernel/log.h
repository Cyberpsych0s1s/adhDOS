#pragma once
enum log_level { LOG_ERROR, LOG_WARN, LOG_INFO, LOG_DEBUG };
void log_set_level(enum log_level level);
void klog(enum log_level level, const char *format, ...)
    __attribute__((format(printf, 2, 3)));
#define KERROR(...) klog(LOG_ERROR, __VA_ARGS__)
#define KWARN(...)  klog(LOG_WARN, __VA_ARGS__)
#define KINFO(...)  klog(LOG_INFO, __VA_ARGS__)
#define KDEBUG(...) klog(LOG_DEBUG, __VA_ARGS__)
