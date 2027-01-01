# adhDOS v0.2.1 kernel guide

## Build and test

Run these from the repository root on Linux or WSL. The build uses GCC with
32-bit multilib, GNU Make, binutils, GRUB i386 tools and xorriso. Tests use
Bash, Python 3, GNU timeout and qemu-system-i386.

| Command | Result |
| --- | --- |
| `make`, `make release`, `make iso` | Build `build/adhDOS.iso` |
| `make headers` | Stage public headers in the selected sysroot |
| `make build` | Compile and stage the kernel, libk and shell without GRUB |
| `make debug` | Build `build/adhDOS-debug.iso` with `panic` and `panic assert` |
| `make selftest` | Build `build/adhDOS-selftest.iso` with allocator, paging and process tests |
| `make run`, `make run-debug` | Build and launch the release or debug guest |
| `make test` | Run isolated builds and headless QEMU checks |
| `make clean` | Remove only `build/` |
| `make rebuild` | Clean, then build an ISO |
| `make help` | Print a command summary |

The root Makefile includes the component rules. Run Make from this directory.
Each profile has its own kernel, libc, user, sysroot and isodir directories
under `build/release/`, `build/debug/` or `build/selftest/`. The default
architecture is i386. Use `MODE=debug` or `MODE=selftest` to select a profile
for a partial build. Toolchain and emulator defaults live in `config.mk`.

```sh
make -j8 release debug selftest
make run RAM=512M
make run-debug LOG=debug REVEAL=off
make build MODE=debug
```

Use `ADHDOS_CMDLINE="quiet reveal=off" make iso` to replace the generated
boot options. Changing boot options only updates GRUB and the image.
Use `QEMU_FLAGS` to override the default `-serial stdio -nic none`.

Type in the guest window. The terminal and COM1 receive kernel logs. Debug
commands intentionally halt the guest. `panic` raises an invalid opcode and
`panic assert` exercises a failed invariant. A release build retains fatal
diagnostics and assertions while disabling both shell triggers.

## Boot options and logging

The kernel consumes the Multiboot command line before initializing physical
memory. Options are whitespace separated, with the last recognized setting
winning. Keep the command line within 255 bytes. The ISO builder restricts
characters before inserting the options into GRUB.

| Option | Effect |
| --- | --- |
| `log=error` | Only errors |
| `quiet` or `log=warn` | Warnings and errors |
| `log=info` | Default, includes boot and process events |
| `log=debug` | Adds memory layout and scheduler details |
| `reveal=off` or `reveal=on` | Show the shell immediately or animate startup (default) |

Include `<kernel/log.h>` and use `KDEBUG`, `KINFO`, `KWARN` and `KERROR`.
Each call prefixes seconds since boot and the severity. Include a newline.
Messages run synchronously with interrupts masked on this single-CPU kernel.
Keep them short. Self-test reports and fatal diagnostics bypass filtering.

## Failure handling

Return a negative error from recoverable operations. Use `<kernel/panic.h>`
for unrecoverable errors and internal invariants. Avoid assertions for user input.

```c
if (!boot_image) PANIC("Missing boot image");
if (fatal_status) PANIC_CODE("Initialization failed", fatal_status);
KASSERT(task->queue_level >= 0);
```

The macros supply file, line and function. Assertions evaluate the expression
once in all modes. CPU exceptions instead report the saved instruction pointer
and error code. The stack trace stops at invalid or unavailable frames.
The panic path draws directly to VGA and uses bounded serial output.

## Porting boundaries

`kernel/include/kernel/arch.h` defines the platform operations used by boot,
scheduling, task preparation, clocks, user buffer checks and power management.
The i386 implementation constructs the initial interrupt return frame in
`kernel/arch/i386/platform.c`. The private CPU exception layout is in
`kernel/arch/i386/interrupts/frame.h`. The generic dispatcher is in
`kernel/kernel/syscall.c`. The current build still targets 32-bit x86 with
Multiboot, i386 paging and VGA. Shutdown uses the QEMU PC power register.

See [the syscall ABI](syscalls.md) for the userspace interface.
