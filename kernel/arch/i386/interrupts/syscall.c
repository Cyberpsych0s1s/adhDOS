#include <kernel/arch.h>
#include <kernel/process.h>
#include <kernel/memory.h>
#include <errno.h>

bool arch_user_buffer(const void *buf, size_t count, bool writable) {
  uintptr_t start = (uintptr_t)buf;
  if (!count) return true;
  if (start < USER_BASE || count - 1 > 0xffffffffu - start) return false;
  address_space_t *mm = process_current()->mm;
  uint32_t required = PAGE_PRESENT | PAGE_USER | (writable ? PAGE_WRITE : 0);
  uintptr_t last = PAGE_FRAME(start + count - 1);
  for (uintptr_t page = PAGE_FRAME(start); ; page += PAGE_SIZE) {
    uint32_t dir = (*mm->directory)[PAGE_DIR_INDEX(page)];
    if ((dir & required) != required || (dir & PAGE_SIZE_4MB)) return false;
    page_table_t *table = (page_table_t *)PAGE_FRAME(dir);
    if (((*table)[PAGE_TABLE_INDEX(page)] & required) != required) return false;
    if (page == last) return true;
  }
}

int arch_reboot(void) {
    // PC keyboard controller reset pulse.
    for (unsigned i = 0; i < 100000; ++i) {
      uint8_t status;
      asm volatile("inb $0x64, %0" : "=a"(status));
      if (!(status & 2)) {
        asm volatile("outb %0, $0x64" :: "a"((uint8_t)0xfe));
        break;
      }
    }
    return -EIO;
}

int arch_shutdown(void) {
    // QEMU i440FX PM1a control register, S5 sleep enable.
    asm volatile("outw %0, %1" :: "a"((uint16_t)0x2000), "d"((uint16_t)0x604));
    return -EIO;
}

#ifdef ADHDOS_DEBUG
_Noreturn void arch_debug_fault(void) {
  asm volatile("ud2");
  __builtin_unreachable();
}
#endif
