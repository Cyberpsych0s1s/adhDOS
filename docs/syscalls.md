# adhDOS v0.2.1 syscall ABI

Use `user/syscall.h` in flat i386 programs. Numbers and output structures live
in `kernel/include/kernel/syscall.h`. Enter with `int $0x80`. EAX holds the
number on entry and the signed result on return. EBX, ECX and EDX carry the
three arguments below. Set unused arguments to zero.

| EAX | Operation | EBX | ECX | EDX | Success |
| ---: | --- | --- | --- | --- | --- |
| 0 | YIELD | | | | 0 after rescheduling |
| 1 | EXIT | status | | | Does not return |
| 2 | Unassigned | | | | |
| 3 | READ | 0 | writable buffer | capacity | Bytes read, blocks for committed input |
| 4 | WRITE | 1 or 2 | readable buffer | length | Bytes written to VGA |
| 5, 6 | OPEN, CLOSE | | | | Reserved for filesystem work |
| 7 | TTY_REVEAL | | | | 0, resets terminal using boot reveal setting |
| 8 | SYSINFO | | system_info pointer | | 0 |
| 9 | NEXT_PROCESS | previous PID | process_info pointer | | Next PID or 0 at end |
| 10 | KILL | PID | | | 0, self-termination does not return |
| 11 | REBOOT | | | | Resets guest |
| 12 | SHUTDOWN | | | | Powers off supported guest |
| 13 | PANIC | 0 for fault, 1 for assertion | | | Debug only, halts guest |

Start process iteration at PID 0. PIDs are reused after reaping. Each call
reads the live table. The kernel fills a 52-byte process record containing
three 32-bit integers (PID, queue, user flag), an 8-byte state and a 32-byte
name. The 12-byte system record contains total managed KiB, free KiB and
uptime in seconds, each unsigned 32-bit.

## Error convention

`raw_syscall()` returns a negative errno on failure. The `syscall()`, `read()`
and `write()` wrappers return -1 and store the positive code in `errno`.
Success leaves errno alone. Include `<errno.h>` for the constants. The current
single-threaded flat binary ABI reserves four bytes above initial ESP for this
per-process word. A future ELF loader will need to provide equivalent storage.

| Error | Meaning |
| --- | --- |
| EPERM | Protected kernel task |
| ESRCH | Missing or already terminated process |
| EIO | Power operation returned |
| EBADF | Wrong descriptor for read or write |
| EFAULT | Buffer outside allowed pages, wrapped range or invalid access |
| EINVAL | Nonpositive kill PID or invalid debug panic argument |
| ENOSYS | Unassigned number, reserved operation or disabled debug call |

Zero-length I/O on a valid descriptor returns 0 without touching the pointer.
User ranges are checked page by page. System control calls currently assume
a trusted shell. There is no account or capability model yet.
