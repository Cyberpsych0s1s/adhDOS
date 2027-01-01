"""Exercise guest-only v0.2 controls in an isolated QEMU PC."""
import subprocess
import sys
import time
from pathlib import Path

mode = sys.argv[1]
image = "build/adhDOS-debug.iso" if mode in ("debug", "assert") else "build/adhDOS.iso"
log = Path("session.log")
vm = subprocess.Popen([
    "qemu-system-i386", "-display", "none", "-nic", "none", "-m", "256",
    "-cdrom", image, "-serial", "file:session.log", "-monitor", "stdio"
], stdin=subprocess.PIPE, stdout=subprocess.DEVNULL, text=True)


def monitor(command):
    print(command, file=vm.stdin, flush=True)


def keys(sequence):
    for key in sequence:
        monitor("sendkey " + ("spc" if key == " " else key) + " 25")
        time.sleep(.07)


def run(line):
    keys(line)
    keys(["ret"])


def screen():
    path = Path("session.bin")
    path.unlink(missing_ok=True)
    monitor('pmemsave 0xb8000 7200 "session.bin"')
    for _ in range(100):
        time.sleep(.02)
        if path.exists() and path.stat().st_size == 7200:
            data = path.read_bytes()[::2]
            return "\n".join(data[i:i+80].decode("ascii", "replace").rstrip()
                             for i in range(0, len(data), 80)).strip()
    raise TimeoutError("Could not read VGA")


def expect(text):
    for _ in range(60):
        contents = screen()
        if text in contents:
            return
        time.sleep(.12)
    raise AssertionError((text, contents, log.read_text()[-900:]))


def session(count):
    for _ in range(100):
        if log.exists() and log.read_text().count("adhSH started") >= count:
            break
        time.sleep(.1)
    else:
        raise AssertionError(log.read_text()[-1000:])
    expect("adhSH>")


try:
    if mode == "quiet":
        expect("adhSH>")
        assert " INFO]" not in log.read_text() and " DEBUG]" not in log.read_text()
        run("version")
        expect("adhSH> version\nadhDOS v0.2.1")
        print("quiet boot PASS")
    else:
        session(1)
    if mode == "assert":
        assert "DEBUG] Startup reveal off" in log.read_text()
        run("panic assert")
        expect("System halted")
        expect("Assertion failed: arg == 0")
        expect("syscall.c:")
        expect("syscall_dispatch")
        monitor("screendump assertion.png -f png")
        time.sleep(.4)
        assert "syscall_dispatch" in log.read_text()
        print("boot options and source-aware KASSERT PASS")
    elif mode == "debug":
        run("panic")
        expect("System halted")
        expect("Invalid Opcode")
        expect("ACID DEATH")
        expect("TRACE")
        expect("EFLAGS")
        expect("EXCEPTION 0x06")
        snapshot = screen()
        for field in ("EIP", "ERROR", "EAX", "EBX", "ECX", "EDX", "ESI", "EDI",
                      "EBP", "ESP", "EFLAGS", "CR0", "CR2", "CR3", "UPTIME",
                      "adhSH", "PID", "QUEUE", "KiB", " <- "):
            assert field in snapshot, field
        monitor("screendump panic.png -f png")
        time.sleep(.4)
        assert "KERNEL PANIC" in log.read_text()
        assert "CPU SNAPSHOT" in log.read_text() and "TRACE" in log.read_text()
        print("debug panic PASS")
    elif mode == "shell":
        run("clear")
        keys("echo acd")
        keys(["left", "left", "b", "right", "backspace", "z", "ret"])
        expect("echo abzd\nabzd\nadhSH>")
        run("kill 1")
        expect("protected PID")
        run("panic")
        expect("Unknown command: panic")
        run("exit")
        session(2)
        run("kill 3")
        session(3)
        assert "exiting with code 137" in log.read_text()
        run("echo alive")
        expect("echo alive\nalive\nadhSH>")
        run("reboot")
        session(4)
        assert log.read_text().count("Starting scheduler.") == 2
        run("shutdown")
        assert vm.wait(timeout=6) == 0
        print("editing, PID protection, exit, kill, reboot and shutdown PASS")
finally:
    if vm.poll() is None:
        vm.terminate()
        vm.wait(timeout=5)
