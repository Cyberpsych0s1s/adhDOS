#include <kernel/arch.h>
#include <kernel/boot.h>
#include <kernel/log.h>
#include <kernel/panic.h>
#include <kernel/version.h>
#include <kernel/keyboard.h>
#include <kernel/memory.h>
#include <kernel/multiboot.h>
#include <kernel/paging.h>
#include <kernel/process.h>
#include <kernel/sched.h>
#include <stdio.h>

#ifdef ADHDOS_SELFTEST
void test_task_1(void) {
  printf("Task 1: Monitor started.\n");
  int loop_count = 0;

  while (1) {
    printf("\n--- Monitor Check %d ---\n", loop_count++);
    process_print_all();
    for (volatile int i = 0; i < 5000000; i++);
  }
}

void test_task_2(void) {
  printf("Task 2: Started. I will live for 3 loops, then exit.\n");

  for (int i = 1; i <= 3; i++) {
    printf("Task 2: Loop %d of 3...\n", i);
    for (volatile int j = 0; j < 25000; j++);
  }

  printf("Task 2: Calling process_exit(123) now!\n");
  process_exit(123);
}

static volatile unsigned completed;

static void short_task(void) {
  completed++;
  process_exit(0);
}

static bool boot_tests(void) {
  if (!memory_run_tests()) return false;
  address_space_t *a = paging_create_address_space();
  address_space_t *b = paging_create_address_space();
  address_space_t *kernel = paging_get_kernel_space();
  uint32_t x = pmm_alloc_page(), y = pmm_alloc_page();
  if (!a || !b || !x || !y || x == y ||
      !paging_map_page(a, USER_CODE_VA, x, PAGE_USER) ||
      !paging_map_page(b, USER_CODE_VA, y, PAGE_USER) ||
      paging_get_physical(a, USER_CODE_VA) != x ||
      paging_get_physical(b, USER_CODE_VA) != y ||
      paging_is_mapped(kernel, USER_CODE_VA) ||
      paging_get_physical(kernel, 0x400000) != 0x400000)
    return false;
  paging_destroy_address_space(a);
  if (paging_get_physical(b, USER_CODE_VA) != y) return false;
  paging_destroy_address_space(b);
  printf("Private mappings: PASS\n");

  // With only idle and the reaper present, yield returns after cleanup.
  for (unsigned i = 0; i < 1000; i++) {
    task_t *child = process_create("short", short_task, 0);
    if (!child) return false;
    int pid = child->pid;
    process_yield();
    if (completed != i + 1 || process_get_by_pid(pid)) return false;
  }
  printf("1000 create/exit/reap cycles: PASS\n");
  return true;
}
#endif

void kernel_main(multiboot_info_t *mboot_info, uint32_t magic) {
  arch_init();
  if (magic != MULTIBOOT_BOOTLOADER_MAGIC || !mboot_info)
    PANIC("Invalid Multiboot handoff");
  if (mboot_info->flags & MULTIBOOT_FLAG_CMDLINE)
    boot_parse((const char *)mboot_info->cmdline);
  KINFO("adhDOS v" ADHDOS_VERSION " starting\n");
  KDEBUG("Startup reveal %s\n", boot_reveal_enabled() ? "on" : "off");
  keyboard_init();
  memory_init(mboot_info);
  paging_init();

  arch_enable_devices();

  // Publish all boot tasks and mappings before allowing a timer switch.

  KINFO("adhDOS Kernel: Initializing Multitasking...\n");

  scheduler_init();
  process_init();

#ifdef ADHDOS_SELFTEST
  KASSERT(boot_tests());
  process_create("monitor", test_task_1, 0);
  process_create("doomed", test_task_2, 0);
#endif

  if (!(mboot_info->flags & MULTIBOOT_FLAG_MODS) || !mboot_info->mods_count)
    PANIC("Missing adhSH module");
  multiboot_module_t *mod = (multiboot_module_t *)mboot_info->mods_addr;
  KASSERT(mod->mod_end > mod->mod_start);
  process_start_shell(mod->mod_start, mod->mod_end - mod->mod_start);

  KINFO("Starting scheduler.\n");
  arch_interrupts(true);

  for (;;) {
    arch_idle();
  }
}
