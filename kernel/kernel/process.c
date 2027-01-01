#include <kernel/keyboard.h>
#include <kernel/arch.h>
#include <kernel/log.h>
#include <errno.h>
#include <kernel/panic.h>
#include <kernel/memory.h>
#include <kernel/paging.h>
#include <kernel/process.h>
#include <kernel/sched.h>
#include <stdio.h>
#include <string.h>

task_t *process_table[MAX_PROCESSES];
task_t *current_task = NULL;
task_t *idle_process = NULL;
static task_t *reaper;

// A PID names a live table slot. Reaping releases it for reuse.
static int free_slot(void) {
  for (int i = 0; i < MAX_PROCESSES; i++)
    if (!process_table[i]) return i;
  return -1;
}

void reaper_task(void);

void idle_task(void) {
  while (1) {
    arch_idle();
  }
}

void process_init(void) {
  memset(process_table, 0, sizeof(process_table));
  current_task = NULL;

  idle_process = process_create("idle", idle_task, IDLE_PRIORITY);
  if (!idle_process) PANIC("Failed to create idle process");

  // Idle is the fallback, never a competitor in the lowest queue.
  scheduler_dequeue(idle_process);
  reaper = process_create("reaper", reaper_task, 10);
  if (!reaper) PANIC("Failed to create reaper");

  current_task = idle_process;
}

task_t *process_create(const char *name, void (*entry_point)(void),
                       int priority) {
  int slot = free_slot();
  if (slot < 0) {
    return NULL;
  }

  task_t *task = (task_t *)kmalloc(sizeof(task_t));
  if (!task) {
    return NULL;
  }

  memset(task, 0, sizeof(task_t));

  task->pid = slot + 1;
  strncpy(task->name, name, TASK_NAME_MAX - 1);
  task->name[TASK_NAME_MAX - 1] = '\0';

  task->state = TASK_RUNNING;
  task->policy = SCHED_NORMAL;
  task->priority = priority;
  task->queue_level = (priority == IDLE_PRIORITY) ? NUM_QUEUES - 1 : 0;
  task->time_slice = queue_slices[task->queue_level];
  task->time_remaining = task->time_slice;

  task->kernel_stack = kmalloc(KERNEL_STACK_SIZE);
  if (!task->kernel_stack) {
    kfree(task);
    return NULL;
  }

  task->mm = paging_create_address_space();
  if (!task->mm) {
    kfree(task->kernel_stack);
    kfree(task);
    return NULL;
  }

  arch_prepare_task(task, (uintptr_t)entry_point);

  process_table[slot] = task;

  scheduler_enqueue(task);

  return task;
}

task_t *process_create_user(const char *name, uint32_t entry_va, int priority) {
  int slot = free_slot();
  if (slot < 0)
    return NULL;

  task_t *task = (task_t *)kmalloc(sizeof(task_t));
  if (!task)
    return NULL;

  memset(task, 0, sizeof(task_t));

  task->pid = slot + 1;
  strncpy(task->name, name, TASK_NAME_MAX - 1);
  task->name[TASK_NAME_MAX - 1] = '\0';

  task->state = TASK_RUNNING;
  task->policy = SCHED_NORMAL;
  task->priority = priority;
  task->queue_level = 0;
  task->is_user = true;
  task->time_slice = queue_slices[task->queue_level];
  task->time_remaining = task->time_slice;

  task->kernel_stack = kmalloc(KERNEL_STACK_SIZE);
  if (!task->kernel_stack) {
    kfree(task);
    return NULL;
  }

  task->mm = paging_create_address_space();
  if (!task->mm) {
    kfree(task->kernel_stack);
    kfree(task);
    return NULL;
  }

  uint32_t user_stack_phys = pmm_alloc_page();
  if (!user_stack_phys) {
    paging_destroy_address_space(task->mm);
    kfree(task->kernel_stack);
    kfree(task);
    return NULL;
  }
  memset((void *)user_stack_phys, 0, PAGE_SIZE);
  if (!paging_map_page(task->mm, USER_STACK_BOTTOM, user_stack_phys,
                       PAGE_PRESENT | PAGE_WRITE | PAGE_USER)) {
    pmm_free_page(user_stack_phys);
    paging_destroy_address_space(task->mm);
    kfree(task->kernel_stack);
    kfree(task);
    return NULL;
  }

  arch_prepare_task(task, entry_va);

  process_table[slot] = task;

  scheduler_enqueue(task);
  return task;
}

// GRUB's original module remains reserved. Each session owns its mapped
// frames so ordinary address-space teardown can free them on exit.
static uint32_t shell_image, shell_size;
static task_t *shell;
static unsigned session_start, rapid_faults;

void process_start_shell(uint32_t image, uint32_t size) {
  shell_image = image;
  shell_size = size;
  session_start = timer_uptime_seconds();
  if (!size || size > USER_STACK_BOTTOM - USER_CODE_VA)
    PANIC("Invalid adhSH image");
  shell = process_create_user("adhSH", USER_CODE_VA, 0);
  if (!shell) PANIC("Cannot create adhSH");
  for (uint32_t offset = 0; offset < size; offset += PAGE_SIZE) {
    uint32_t frame = pmm_alloc_page();
    if (!frame) PANIC("No memory for adhSH");
    unsigned bytes = size - offset;
    if (bytes > PAGE_SIZE) bytes = PAGE_SIZE;
    memset((void *)frame, 0, PAGE_SIZE);
    memcpy((void *)frame, (void *)(image + offset), bytes);
    if (!paging_map_page(shell->mm, USER_CODE_VA + offset, frame, PAGE_USER))
      PANIC("Cannot map adhSH");
  }
  KINFO("adhSH started (PID %d)\n", shell->pid);
}

void process_destroy(task_t *task) {
  if (!task)
    return;

  for (int i = 0; i < MAX_PROCESSES; i++) {
    if (process_table[i] == task) {
      process_table[i] = NULL;
      break;
    }
  }

  if (task->mm) {
    paging_destroy_address_space(task->mm);
  }
  if (task->kernel_stack) {
    kfree(task->kernel_stack);
  }
  kfree(task);
}

task_t *process_current(void) { return current_task; }

void process_set_current(task_t *task) { current_task = task; }

// Called with interrupts disabled. A task belongs to exactly one queue.
static void terminate(task_t *current, int exit_code) {
  if (current->state == TASK_RUNNING)
    scheduler_dequeue(current);
  else
    keyboard_cancel_read(current);
  current->exit_code = exit_code;
  current->state = TASK_ZOMBIE;

  KINFO("Process %d (%s) exiting with code %d\n", current->pid, current->name,
         exit_code);

  if (reaper && reaper->state == TASK_INTERRUPTIBLE) {
    reaper->state = TASK_RUNNING;
    scheduler_enqueue(reaper);
  }
}

int process_kill(int pid) {
  task_t *target = process_get_by_pid(pid);
  if (pid <= 0) return -EINVAL;
  if (!target || (target->state != TASK_RUNNING && target->state != TASK_INTERRUPTIBLE))
    return -ESRCH;
  if (!target->is_user) return -EPERM;
  if (target == process_current()) process_exit(137);
  terminate(target, 137);
  return 0;
}

void process_exit(int exit_code) {
  arch_interrupts(false);
  terminate(process_current(), exit_code);
  // Switch through the interrupt return path before the reaper frees our stack.
  process_yield();
  for (;;)
    arch_idle();
}

void process_yield(void) {
  arch_yield();
}

void process_print_all(void) {
  printf("\n=== Process Table ===\n");
  printf("PID\tName\t\tState\tMode\tPrio\tQ\n");

  for (int i = 0; i < MAX_PROCESSES; i++) {
    task_t *task = process_table[i];
    if (task) {
      const char *state_str;
      switch (task->state) {
      case TASK_RUNNING:
        state_str = "RUN";
        break;
      case TASK_INTERRUPTIBLE:
        state_str = "SLEEP";
        break;
      case TASK_UNINTERRUPTIBLE:
        state_str = "USLEEP";
        break;
      case TASK_ZOMBIE:
        state_str = "ZOMBIE"; 
        break;
      case TASK_DEAD:
        state_str = "DEAD";
        break;
      default:
        state_str = "UNKNOWN";
        break;
      }

      printf("%d\t%s\t\t%s\t%s\tp=%d\tq=%d\n", task->pid, task->name, state_str,
             task->is_user ? "U" : "K", task->priority, task->queue_level);
    }
  }
  printf("=====================\n\n");
}

task_t *process_get_by_pid(int pid) {
  return pid > 0 && pid <= MAX_PROCESSES ? process_table[pid - 1] : NULL;
}

void reaper_task(void) {
  while (1) {
    // Keep the scan and transition to sleep atomic with respect to exit.
    arch_interrupts(false);
    for (int i = 0; i < MAX_PROCESSES; i++) {
      task_t *task = process_table[i];
      if (task && task->state == TASK_ZOMBIE) {
        KINFO("Reaper: Killing Task (%d)\n", task->pid);
        bool restart = task == shell;
        if (restart) {
          if (task->exit_code != 0 && task->exit_code != 137 &&
              timer_uptime_seconds() - session_start < 3)
            rapid_faults++;
          else
            rapid_faults = 0;
          if (rapid_faults >= 3)
            PANIC_CODE("adhSH repeatedly failed during startup", task->exit_code);
        }
        process_destroy(task);
        if (restart) {
          keyboard_reset_input();
          process_start_shell(shell_image, shell_size);
        }
      }
    }
    reaper->state = TASK_INTERRUPTIBLE;
    scheduler_dequeue(reaper);
    process_yield();
    arch_interrupts(true);
  }
}
