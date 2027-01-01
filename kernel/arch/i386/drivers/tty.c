#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "vga.h"
#include <kernel/tty.h>

enum { VGAWIDTH = 80, VGAHEIGHT = 45 };
static uint16_t *const VGAMEMORY = (uint16_t *)0xB8000;

static size_t terminal_row;
static size_t terminal_column;
static uint8_t terminal_color;
static uint16_t *terminal_buffer;
static uint16_t pending[VGAHEIGHT * VGAWIDTH];
static size_t next_row;

static void terminal_clear(void) {
  terminal_row = 0;
  terminal_column = 0;
  for (size_t x = 0; x < VGAWIDTH; x++) {
    for (size_t y = 0; y < VGAHEIGHT; y++) {
      const size_t index = y * VGAWIDTH + x;
      terminal_buffer[index] = vga_entry(' ', terminal_color);
    }
  }
}

void terminal_reveal_start(void) {
  terminal_buffer = VGAMEMORY;
  terminal_clear();
  terminal_buffer = pending;
  terminal_clear();
  next_row = 0;
}

bool terminal_reveal_tick(void) {
  if (terminal_buffer == VGAMEMORY)
    return false;

  if (next_row >= terminal_row) {
    memcpy(VGAMEMORY, pending, sizeof(pending));
    terminal_buffer = VGAMEMORY;
    return false;
  }

  size_t offset = next_row * VGAWIDTH;
  memcpy(VGAMEMORY + offset, pending + offset, VGAWIDTH * sizeof(*pending));
  next_row++;
  return true;
}

static void vga_register(uint16_t port, uint8_t index, uint8_t value) {
  uint16_t pair = index | ((uint16_t)value << 8);
  asm volatile("outw %0, %1" :: "a"(pair), "d"(port) : "memory");
}

static void vga_palette(uint8_t index, uint8_t red, uint8_t green, uint8_t blue) {
  asm volatile("outb %0, %1" :: "a"(index), "d"((uint16_t)0x3C8));
  asm volatile("outb %0, %1" :: "a"((uint8_t)(red >> 2)), "d"((uint16_t)0x3C9));
  asm volatile("outb %0, %1" :: "a"((uint8_t)(green >> 2)), "d"((uint16_t)0x3C9));
  asm volatile("outb %0, %1" :: "a"((uint8_t)(blue >> 2)), "d"((uint16_t)0x3C9));
}

static void vga_braille_font(void) {
  static const uint8_t dots[4][2] = {{1,8}, {2,16}, {4,32}, {64,128}};
  volatile uint8_t *font = (volatile uint8_t *)0xA4000;
  vga_register(0x3C4, 2, 4);
  vga_register(0x3C4, 4, 7);
  vga_register(0x3CE, 4, 2);
  vga_register(0x3CE, 5, 0);
  vga_register(0x3CE, 6, 4);
  for (unsigned pattern = 0; pattern < 256; pattern++) {
    for (unsigned row = 0; row < 4; row++) {
      uint8_t pixels = (pattern & dots[row][0] ? 0xE0 : 0) |
                       (pattern & dots[row][1] ? 0x0E : 0);
      for (unsigned y = 0; y < 4; y++)
        font[pattern * 32 + row * 4 + y] = y == 3 ? 0 : pixels;
    }
  }
  vga_register(0x3C4, 2, 3);
  vga_register(0x3C4, 4, 3);
  vga_register(0x3CE, 4, 0);
  vga_register(0x3CE, 5, 0x10);
  vga_register(0x3CE, 6, 0x0E);
  vga_register(0x3C4, 3, 1);
}

static void vga_text_80x45(void) {
  const uint16_t crtc = 0x3D4;
  vga_register(0x3C4, 1, 1);
  vga_register(crtc, 0x11, 0x0A);
  vga_register(crtc, 0x06, 0xEC);
  vga_register(crtc, 0x07, 0xF0);
  vga_register(crtc, 0x09, 0x6F);
  vga_register(crtc, 0x10, 0xD5);
  vga_register(crtc, 0x11, 0x8A);
  vga_register(crtc, 0x12, 0xCF);
  vga_register(crtc, 0x15, 0xD0);
  vga_register(crtc, 0x16, 0xEA);
  vga_register(crtc, 0x0A, 14);
  vga_register(crtc, 0x0B, 15);
}

void terminal_cursor(size_t back) {
  size_t end = terminal_row * VGAWIDTH + terminal_column;
  size_t position = end >= back ? end - back : 0;
  vga_register(0x3D4, 0x0E, position >> 8);
  vga_register(0x3D4, 0x0F, position);
}

void terminal_initialize(void) {
  vga_text_80x45();
  vga_braille_font();
  vga_palette(0, 0x0B, 0x0B, 0x10);
  vga_palette(7, 0xF5, 0xEF, 0xDB);
  vga_palette(0x3A, 0xBB, 0xFF, 0x35);
  vga_palette(0x3F, 0xF5, 0xEF, 0xDB);
  terminal_color = vga_entry_color(VGA_COLOR_WHITE, VGA_COLOR_BLACK);
  terminal_buffer = VGAMEMORY;
  terminal_clear();
}

void terminal_panic_mode(void) {
  vga_register(0x3D4, 0x0A, 0x20);
  // VGA bit 3 selects the ASCII font. Its low bank holds the Braille glyphs.
  vga_palette(2, 0xBB, 0xFF, 0x35);
  vga_palette(3, 0x4A, 0x68, 0x29);
  vga_palette(4, 0xF5, 0xEF, 0xDB);
  vga_palette(0x38, 0x0B, 0x0B, 0x10);
  vga_palette(0x3B, 0x85, 0x9A, 0x77);
}

void terminal_scroll(void) {
  for (size_t y = 0; y < VGAHEIGHT - 1; y++) {
    for (size_t x = 0; x < VGAWIDTH; x++) {
      const size_t dst_index = y * VGAWIDTH + x;
      const size_t src_index = (y + 1) * VGAWIDTH + x;
      terminal_buffer[dst_index] = terminal_buffer[src_index];
    }
  }

  for (size_t x = 0; x < VGAWIDTH; x++) {
    const size_t index = (VGAHEIGHT - 1) * VGAWIDTH + x;
    terminal_buffer[index] = vga_entry(' ', terminal_color);
  }
}

static void terminal_cell(uint8_t glyph, uint8_t color) {
  terminal_buffer[terminal_row * VGAWIDTH + terminal_column] = vga_entry(glyph, color);
  if (++terminal_column == VGAWIDTH) {
    terminal_column = 0;
    if (++terminal_row == VGAHEIGHT) {
      terminal_scroll();
      terminal_row = VGAHEIGHT - 1;
    }
  }
}

void terminal_putchar(char c) {
  if (c == '\t')
    c = ' ';
  if (c == '\f') {
    terminal_buffer = VGAMEMORY;
    terminal_clear();
  } else if (c == '\n') {
    terminal_column = 0;
    if (++terminal_row == VGAHEIGHT) {
      terminal_scroll();
      terminal_row = VGAHEIGHT - 1;
    }
  } else if (c == '\r') {
    terminal_column = 0;
  } else if (c == '\b') {
    if (terminal_column > 0) {
      terminal_column--;
    } else if (terminal_row > 0) {
      terminal_row--;
      terminal_column = VGAWIDTH - 1;
    }
    const size_t index = terminal_row * VGAWIDTH + terminal_column;
    terminal_buffer[index] = vga_entry(' ', terminal_color);
  } else {
    terminal_cell(c, terminal_color);
  }
}

void terminal_write(const char *data, size_t size) {
  const uint8_t *bytes = (const uint8_t *)data;
  for (size_t i = 0; i < size;) {
    if (size - i >= 3 && bytes[i] == 0xE2 && (bytes[i+1] & 0xFC) == 0xA0 &&
        (bytes[i+2] & 0xC0) == 0x80) {
      uint8_t pattern = ((bytes[i+1] & 3) << 6) | (bytes[i+2] & 63);
      terminal_cell(pattern, VGA_COLOR_LIGHT_GREY);
      i += 3;
    } else if (size - i >= 5 && !memcmp(data + i, "\033[92m", 5)) {
      terminal_color = VGA_COLOR_LIGHT_GREEN;
      i += 5;
    } else if (size - i >= 4 && !memcmp(data + i, "\033[0m", 4)) {
      terminal_color = VGA_COLOR_WHITE;
      i += 4;
    } else {
      terminal_putchar(data[i++]);
    }
  }
  terminal_cursor(0);
}

void terminal_writestring(const char *data) {
  terminal_write(data, strlen(data));
}
