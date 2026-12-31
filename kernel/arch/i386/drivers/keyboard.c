#include <kernel/keyboard.h>
#include <kernel/tty.h>
#include <kernel/irq.h>
#include <stdint.h>
#include <stdio.h>

#define KEYBOARD_BUFFER_SIZE 256

keyboard_state_t keyboard_state = {0};

typedef struct {
    char normal;
    char shifted;
} keymap_t;

typedef struct {
    char data[KEYBOARD_BUFFER_SIZE];
    uint32_t head;
    uint32_t tail;
} keyboard_buffer_t;

static const keymap_t keymap[128] = {
    [KEY_ESC]       = {27,   27},
    [KEY_BACKSPACE] = {'\b', '\b'},
    [KEY_TAB]       = {'\t', '\t'},
    [KEY_ENTER]     = {'\n', '\n'},
    [KEY_SPACE]     = {' ',  ' '},

    [0x02] = {'1', '!'}, [0x03] = {'2', '@'},
    [0x04] = {'3', '#'}, [0x05] = {'4', '$'},
    [0x06] = {'5', '%'}, [0x07] = {'6', '^'},
    [0x08] = {'7', '&'}, [0x09] = {'8', '*'},
    [0x0A] = {'9', '('}, [0x0B] = {'0', ')'},
    [0x0C] = {'-', '_'}, [0x0D] = {'=', '+'},

    [0x10] = {'q', 'Q'}, [0x11] = {'w', 'W'},
    [0x12] = {'e', 'E'}, [0x13] = {'r', 'R'},
    [0x14] = {'t', 'T'}, [0x15] = {'y', 'Y'},
    [0x16] = {'u', 'U'}, [0x17] = {'i', 'I'},
    [0x18] = {'o', 'O'}, [0x19] = {'p', 'P'},

    [0x1E] = {'a', 'A'}, [0x1F] = {'s', 'S'},
    [0x20] = {'d', 'D'}, [0x21] = {'f', 'F'},
    [0x22] = {'g', 'G'}, [0x23] = {'h', 'H'},
    [0x24] = {'j', 'J'}, [0x25] = {'k', 'K'},
    [0x26] = {'l', 'L'},

    [0x2C] = {'z', 'Z'}, [0x2D] = {'x', 'X'},
    [0x2E] = {'c', 'C'}, [0x2F] = {'v', 'V'},
    [0x30] = {'b', 'B'}, [0x31] = {'n', 'N'},
    [0x32] = {'m', 'M'},

    [0x1A] = {'[',  '{'}, [0x1B] = {']', '}'},
    [0x27] = {';',  ':'}, [0x28] = {'\'', '"'},
    [0x29] = {'`',  '~'}, [0x2B] = {'\\', '|'},
    [0x33] = {',',  '<'}, [0x34] = {'.', '>'},
    [0x35] = {'/',  '?'},

    [0x37] = {'*', '*'},
    [0x4A] = {'-', '-'},
    [0x4E] = {'+', '+'},
};

static keyboard_buffer_t keyboard_buffer = {0};

_Static_assert(sizeof(keymap_t) == 2, "Invalid keymap entry size");
_Static_assert(sizeof(keymap) == 256, "Invalid keymap table size");
_Static_assert(KEYBOARD_BUFFER_SIZE > 1 &&
               (KEYBOARD_BUFFER_SIZE & (KEYBOARD_BUFFER_SIZE - 1)) == 0,
               "Keyboard buffer size must be a power of two");

void keyboard_init(void) {
    keyboard_state.shift_pressed = false;
    keyboard_state.ctrl_pressed = false;
    keyboard_state.alt_pressed = false;
    keyboard_state.caps_lock_on = false;
    
    printf("Keyboard driver initialized\n");
}

char keyboard_scancode_to_ascii(uint8_t scancode, bool shift) {
    if (scancode >= 128) {
        return 0;
    }

    char ch = keymap[scancode].normal;
    if (ch >= 'a' && ch <= 'z') {
        if (shift != keyboard_state.caps_lock_on) {
            ch = keymap[scancode].shifted;
        }
    } else {
        if (shift) {
            ch = keymap[scancode].shifted;
        }
    }
    return ch;
}

static bool keyboard_buffer_empty(void) {
    return (keyboard_buffer.head == keyboard_buffer.tail);
}

static bool keyboard_buffer_full(void) {
    return ((keyboard_buffer.head + 1) % KEYBOARD_BUFFER_SIZE == keyboard_buffer.tail);
}

static bool keyboard_buffer_push(char ch) {
    if (keyboard_buffer_full()){
        return false;
    } else {
        keyboard_buffer.data[keyboard_buffer.head] = ch;
        keyboard_buffer.head = (keyboard_buffer.head + 1) & (KEYBOARD_BUFFER_SIZE - 1);
    }
    return true;
}

static bool keyboard_buffer_pop(char *ch){
    if (keyboard_buffer_empty() || ch == NULL){
        return false;
    } else {
        *ch = keyboard_buffer.data[keyboard_buffer.tail];
        keyboard_buffer.tail = (keyboard_buffer.tail + 1) & (KEYBOARD_BUFFER_SIZE - 1);
    }
    return true;
}

bool keyboard_try_read(char *ch) {
    uint32_t flags;

    irq_save_disable(&flags);

    if (keyboard_buffer_pop(ch)) {
        irq_restore(flags);
    } else {
        irq_restore(flags);
        return false;
    }

    return true;
}

void keyboard_set_leds(bool caps, bool num, bool scroll) {
    uint8_t led_state = 0;
    if (caps) led_state |= 0x04;
    if (num) led_state |= 0x02;
    if (scroll) led_state |= 0x01;
    
    asm volatile("outb %0, %1" : : "a"((uint8_t)0xED), "Nd"((uint16_t)KEYBOARD_DATA_PORT));
    asm volatile("outb %0, %1" : : "a"(led_state), "Nd"((uint16_t)KEYBOARD_DATA_PORT));
}

void keyboard_handle_interrupt(void) {
    uint8_t scancode;
    asm volatile("inb %1, %0" : "=a"(scancode) : "Nd"((uint16_t)KEYBOARD_DATA_PORT));
    
    bool key_released = scancode & SCANCODE_RELEASED;
    if (key_released) {
        scancode &= ~SCANCODE_RELEASED;
    }
    
    switch (scancode) {
        case KEY_LSHIFT:
        case KEY_RSHIFT:
            keyboard_state.shift_pressed = !key_released;
            break;
            
        case KEY_LCTRL:
            keyboard_state.ctrl_pressed = !key_released;
            break;
            
        case KEY_LALT:
            keyboard_state.alt_pressed = !key_released;
            break;
            
        case KEY_CAPS:
            if (!key_released) {
                keyboard_state.caps_lock_on = !keyboard_state.caps_lock_on;
                keyboard_set_leds(keyboard_state.caps_lock_on, false, false);
            }
            break;
            
        case KEY_F1:
            if (!key_released) {
                printf("[F1 pressed]\n");
            }
            break;
            
        case KEY_F2:
            if (!key_released) {
                printf("[F2 pressed]\n");
            }
            break;
            
        case KEY_ESC:
            if (!key_released) {
                printf("[ESC pressed]\n");
            }
            break;
            
        default:
            if (!key_released) {
                char ascii = keyboard_scancode_to_ascii(scancode, keyboard_state.shift_pressed);
                if (ascii != 0) {
                    if (keyboard_state.ctrl_pressed) {
                        printf("^%c", ascii);
                    } else if (keyboard_state.alt_pressed) {
                        printf("Alt+%c", ascii);
                    } else {
                        if (keyboard_buffer_push(ascii)){
                            terminal_putchar(ascii);
                        }
                    }
                } else {
                    printf("[Unknown key: 0x%x]\n", scancode);
                }
            }
            break;
    }
}