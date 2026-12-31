#ifndef GDT_H
#define GDT_H

#ifndef __ASSEMBLER__
#include <stdint.h>

struct tss_entry {
      uint32_t prev_tss;
      uint32_t esp0;       // kernel stack pointer, updated on every context switch
      uint32_t ss0;        // kernel stack segment, always 0x10, set once
      uint32_t esp1;
      uint32_t ss1;
      uint32_t esp2;
      uint32_t ss2;
      uint32_t cr3;
      uint32_t eip;
      uint32_t eflags;
      uint32_t eax;
      uint32_t ecx;
      uint32_t edx;
      uint32_t ebx;
      uint32_t esp;
      uint32_t ebp;
      uint32_t esi;
      uint32_t edi;
      uint32_t es;
      uint32_t cs;
      uint32_t ss;
      uint32_t ds;
      uint32_t fs;
      uint32_t gs;
      uint32_t ldt;
      uint16_t trap;
      uint16_t iomap_base; // An offset beyond the TSS limit disables the I/O bitmap.
  } __attribute__((packed));

struct gdt_entry {
    uint16_t limit_low;
    uint16_t base_low;
    uint8_t  base_middle;
    uint8_t  access;
    uint8_t  granularity;
    uint8_t  base_high;
} __attribute__((packed));

struct gdt_ptr {
    uint16_t limit;
    uint32_t base;
} __attribute__((packed));

// Access byte flags
#define GDT_ACCESS_PRESENT       0x80
#define GDT_ACCESS_PRIV_RING0    0x00  // Ring 0 (kernel)
#define GDT_ACCESS_PRIV_RING3    0x60  // Ring 3 (user)
#define GDT_ACCESS_CODE_DATA     0x10
#define GDT_ACCESS_EXECUTABLE    0x08
#define GDT_ACCESS_DIRECTION     0x04  // Direction/Conforming
#define GDT_ACCESS_RW            0x02  // Readable (code) / Writable (data)
#define GDT_ACCESS_ACCESSED      0x01

// Granularity flags
#define GDT_GRAN_4K              0x80  // 4KB granularity (1) vs 1B (0)
#define GDT_GRAN_32BIT           0x40  // 32-bit (1) vs 16-bit (0)
#define GDT_GRAN_64BIT           0x20  // 64-bit code segment
#define GDT_GRAN_AVL             0x10  // Available for system use

// Common access bytes
#define GDT_CODE_PL0  (GDT_ACCESS_PRESENT | GDT_ACCESS_PRIV_RING0 | \
                       GDT_ACCESS_CODE_DATA | GDT_ACCESS_EXECUTABLE | \
                       GDT_ACCESS_RW)

#define GDT_DATA_PL0  (GDT_ACCESS_PRESENT | GDT_ACCESS_PRIV_RING0 | \
                       GDT_ACCESS_CODE_DATA | GDT_ACCESS_RW)

#define GDT_CODE_PL3  (GDT_ACCESS_PRESENT | GDT_ACCESS_PRIV_RING3 | \
                       GDT_ACCESS_CODE_DATA | GDT_ACCESS_EXECUTABLE | \
                       GDT_ACCESS_RW)

#define GDT_DATA_PL3  (GDT_ACCESS_PRESENT | GDT_ACCESS_PRIV_RING3 | \
                       GDT_ACCESS_CODE_DATA | GDT_ACCESS_RW)

void gdt_init(void);
void tss_set_kernel_stack(uint32_t esp);

#endif /* __ASSEMBLER__ */

#define KERNEL_CODE_SEGMENT 0x08
#define KERNEL_DATA_SEGMENT 0x10
#define USER_CODE_SEGMENT   0x1B
#define USER_DATA_SEGMENT   0x23
#define TSS_SELECTOR        0x28

#endif /* GDT_H */
