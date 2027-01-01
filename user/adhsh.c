#include "logo.h"
#include "syscall.h"
#include <kernel/version.h>

static const char prompt[] = "adhSH> ";
static const char version[] = "adhDOS v" ADHDOS_VERSION;

static void print(const char *text) {
    size_t len = 0;
    while (text[len])
        len++;
    if (len && write(1, text, len) != (int)len)
        exit(1);
}

static void println(const char *text) {
    print(text);
    print("\n");
}

static void help(const char *args);

static void number(unsigned value) {
    char digits[11];
    char *p = digits + sizeof(digits);
    *--p = '\0';
    do {
        *--p = '0' + value % 10;
        value /= 10;
    } while (value);
    print(p);
}

static void column(const char *s, unsigned width) {
    print(s);
    while (*s++ && width) width--;
    while (width--) print(" ");
}

static void ps(const char *args) {
    (void)args;
    struct process_info task;
    int pid = 0;
    println("PID  MODE    STATE    Q  NAME");
    while ((pid = syscall(SYSCALL_NEXT_PROCESS, pid, &task, 0)) > 0) {
        number(pid);
        print(pid < 10 ? "    " : pid < 100 ? "   " : "  ");
        print(task.user ? "user    " : "kernel  ");
        column(task.state, 9);
        number(task.queue);
        print("  ");
        println(task.name);
    }
    if (pid < 0) println("Cannot read process table.");
}

static int get_info(struct system_info *info) {
    if (syscall(SYSCALL_SYSINFO, 0, info, 0) == 0) return 1;
    println("Cannot read system information.");
    return 0;
}

static void show_memory(const struct system_info *info) {
    print("Memory    ");
    number(info->total_kib - info->free_kib);
    print(" KiB used / ");
    number(info->total_kib);
    print(" KiB total (");
    number(info->free_kib);
    println(" KiB free)");
}

static void show_uptime(const struct system_info *info) {
    unsigned t = info->uptime_seconds;
    print("Uptime    ");
    number(t / 3600);
    print("h ");
    number(t / 60 % 60);
    print("m ");
    number(t % 60);
    println("s");
}

static void mem(const char *args) {
    (void)args;
    struct system_info info;
    if (get_info(&info)) show_memory(&info);
}

static void uptime(const char *args) {
    (void)args;
    struct system_info info;
    if (get_info(&info)) show_uptime(&info);
}

static void sysinfo(const char *args) {
    (void)args;
    struct system_info info;
    if (!get_info(&info)) return;
    print("\033[92m");
    print(version);
    println("\033[0m");
    println("Arch      i386 (32-bit)");
    println("Shell     adhSH");
    show_uptime(&info);
    show_memory(&info);
}

static void clear(const char *args) {
    (void)args;
    print("\f");
}

static void show_version(const char *args) {
    (void)args;
    println(version);
}

static void about(const char *args) {
    (void)args;
    println("adhSH is the interactive shell for adhDOS.");
    println("The OS of tomorrow for the people of yesterday.");
}

static void quit(const char *args) {
    (void)args;
    println("Leaving adhSH.");
    exit(0);
}

static void kill_task(const char *args) {
    int pid = 0;
    while (*args >= '0' && *args <= '9' && pid < 10000)
        pid = pid * 10 + *args++ - '0';
    while (*args == ' ' || *args == '\t') args++;
    if (*args || !pid) {
        println("Usage: kill PID");
        return;
    }
    if (syscall(SYSCALL_KILL, pid, NULL, 0) < 0)
        println(errno == EPERM ? "Cannot kill protected PID." : "No such process.");
}

static void reboot(const char *args) {
    (void)args;
    println("Restarting adhDOS...");
    syscall(SYSCALL_REBOOT, 0, NULL, 0);
    println("Reset unavailable.");
}

static void shutdown(const char *args) {
    (void)args;
    println("Powering off...");
    syscall(SYSCALL_SHUTDOWN, 0, NULL, 0);
    println("Power off unavailable on this machine.");
}

#ifdef ADHDOS_DEBUG
static int matches(const char *a, const char *b);
static void panic(const char *args) {
    if (*args && !matches(args, "assert")) {
        println("Usage: panic [assert]");
        return;
    }
    syscall(SYSCALL_PANIC, *args ? 1 : 0, NULL, 0);
}
#endif

static const struct {
    const char *name;
    const char *description;
    void (*run)(const char *args);
} commands[] = {
    {"help", "List built-in commands", help},
    {"sysinfo", "Show system overview", sysinfo},
    {"ps", "List processes and scheduler queues", ps},
    {"mem", "Show physical memory usage", mem},
    {"uptime", "Show time since boot", uptime},
    {"clear", "Clear the screen", clear},
    {"echo", "Print the text after the command", println},
    {"version", "Show the adhDOS version", show_version},
    {"about", "Describe adhSH", about},
    {"kill", "Terminate a user process by PID", kill_task},
    {"reboot", "Restart the machine", reboot},
    {"shutdown", "Power off (QEMU PC)", shutdown},
#ifdef ADHDOS_DEBUG
    {"panic", "Trigger a CPU fault or use panic assert (debug)", panic},
#endif
    {"exit", "Restart the shell session", quit},
};

static const size_t command_count = sizeof(commands) / sizeof(commands[0]);

static void help(const char *args) {
    (void)args;
    for (size_t i = 0; i < command_count; i++) {
        print("  ");
        print(commands[i].name);
        print(" - ");
        println(commands[i].description);
    }
}

static int space(char ch) {
    return ch == ' ' || ch == '\t';
}

static int matches(const char *a, const char *b) {
    while (*a && *a == *b) {
        a++;
        b++;
    }
    return *a == *b;
}

static void execute(char *line) {
    while (space(*line))
        line++;
    if (!*line)
        return;

    char *args = line;
    while (*args && !space(*args))
        args++;
    if (*args)
        *args++ = '\0';
    while (space(*args))
        args++;

    for (size_t i = 0; i < command_count; i++) {
        if (matches(line, commands[i].name)) {
            commands[i].run(args);
            return;
        }
    }
    print("Unknown command: ");
    println(line);
}

__attribute__((section(".start"))) _Noreturn void _start(void) {
    char line[256];
    syscall(SYSCALL_TTY_REVEAL, 0, NULL, 0);
    print(logo);
    println(version);
    println("Type 'help' for commands.\n");

    for (;;) {
        print(prompt);
        int n = read(0, line, sizeof(line));
        if (n <= 0 || line[n - 1] != '\n')
            exit(1);
        line[n - 1] = '\0';
        execute(line);
    }
}
