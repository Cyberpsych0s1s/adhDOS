#ifndef ADHDOS_ERRNO_H
#define ADHDOS_ERRNO_H
#define EPERM 1
#define ESRCH 3
#define EIO 5
#define EBADF 9
#define ENOMEM 12
#define EFAULT 14
#define EINVAL 22
#define ENOSYS 38

#if !defined(__is_kernel) && !defined(__is_libk)
// The flat user linker reserves the word above the initial stack pointer.
extern int errno;
#endif
#endif
