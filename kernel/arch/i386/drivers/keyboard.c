#include <kernel/keyboard.h>
#include <kernel/tty.h>
#include <kernel/irq.h>
#include <kernel/sched.h>
#include <stdint.h>
#include <kernel/log.h>

#define KEYBOARD_BUFFER_SIZE 256

keyboard_state_t keyboard_state = {0};

typedef struct {
    char normal;
    char shifted;
} keymap_t;

typedef struct {
    char data[KEYBOARD_BUFFER_SIZE];
    uint32_t head;
    uint32_t committed;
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
static task_t *reader_head;
static task_t *reader_tail;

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
    
    KINFO("Keyboard driver initialized\n");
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

static bool keyboard_buffer_push(char ch) {
    uint32_t next = (keyboard_buffer.head + 1) % KEYBOARD_BUFFER_SIZE;
    if (next == keyboard_buffer.tail)
        return false;
    if (ch != '\n' && (next + 1) % KEYBOARD_BUFFER_SIZE == keyboard_buffer.tail)
        return false;

    keyboard_buffer.data[keyboard_buffer.head] = ch;
    keyboard_buffer.head = next;
    if (ch == '\n')
        keyboard_buffer.committed = next;
    return true;
}

static bool keyboard_buffer_pop(char *ch){
    if (keyboard_buffer.tail == keyboard_buffer.committed || ch == NULL){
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

char keyboard_read_char(void) {
    uint32_t flags;
    char ch;
    irq_save_disable(&flags);
    while (!keyboard_buffer_pop(&ch)) {
        task_t *reader = process_current();
        reader->state = TASK_INTERRUPTIBLE;
        scheduler_dequeue(reader);

        if (reader_tail)
            reader_tail->next = reader;
        else
            reader_head = reader;
        reader_tail = reader;
        process_yield();
    }
    irq_restore(flags);
    return ch;
}

static void keyboard_wake_reader(void) {
    task_t *reader = reader_head;
    if (!reader)
        return;

    reader_head = reader->next;
    if (!reader_head)
        reader_tail = NULL;
    reader->next = NULL;
    reader->state = TASK_RUNNING;
    scheduler_enqueue(reader);
}

// Line editing lives here because stdin delivers only committed lines.
enum { HISTORY_SIZE = 8 };
static char history[HISTORY_SIZE][KEYBOARD_BUFFER_SIZE];
static char draft[KEYBOARD_BUFFER_SIZE];
static unsigned history_next, history_count, history_depth;
// The terminal's logical output position stays at the end of the line.
static unsigned suffix;

void keyboard_cancel_read(task_t *reader) {
    task_t *prev = NULL;
    for (task_t *p = reader_head; p; p = p->next) {
        if (p == reader) {
            if (prev) prev->next = p->next;
            else reader_head = p->next;
            if (reader_tail == p) reader_tail = prev;
            p->next = NULL;
            break;
        }
        prev = p;
    }
}

void keyboard_reset_input(void) {
    keyboard_buffer.head = keyboard_buffer.committed = keyboard_buffer.tail = 0;
    history_depth = suffix = 0;
}

static unsigned line_length(void) {
    return (keyboard_buffer.head + KEYBOARD_BUFFER_SIZE - keyboard_buffer.committed)
           % KEYBOARD_BUFFER_SIZE;
}

static void move_cursor(uint8_t key) {
    if (key == 0x4b && suffix < line_length()) suffix++;
    if (key == 0x4d && suffix) suffix--;
    terminal_cursor(suffix);
}

static void copy_line(char *dest) {
    for (unsigned i = keyboard_buffer.committed; i != keyboard_buffer.head;
         i = (i + 1) % KEYBOARD_BUFFER_SIZE)
        *dest++ = keyboard_buffer.data[i];
    *dest = '\0';
}

static void recall_line(bool older) {
    if (older) {
        if (history_depth == history_count) return;
        if (!history_depth) copy_line(draft);
        history_depth++;
    } else {
        if (!history_depth) return;
        history_depth--;
    }
    unsigned slot = (history_next + HISTORY_SIZE - history_depth) % HISTORY_SIZE;
    const char *line = history_depth ? history[slot] : draft;
    while (keyboard_buffer.head != keyboard_buffer.committed) {
        keyboard_buffer.head = (keyboard_buffer.head + KEYBOARD_BUFFER_SIZE - 1)
                               % KEYBOARD_BUFFER_SIZE;
        terminal_putchar('\b');
    }
    while (*line && keyboard_buffer_push(*line))
        terminal_putchar(*line++);
    suffix = 0;
    terminal_cursor(0);
}

static void keyboard_accept_input(char ch) {
    if (ch == '\n') {
        if ((keyboard_buffer.head + 1) % KEYBOARD_BUFFER_SIZE == keyboard_buffer.tail)
            return;
        if (keyboard_buffer.head != keyboard_buffer.committed) {
            copy_line(history[history_next]);
            history_next = (history_next + 1) % HISTORY_SIZE;
            if (history_count < HISTORY_SIZE) history_count++;
        }
        history_depth = 0;
        keyboard_buffer_push(ch);
        terminal_putchar(ch);
        suffix = 0;
        terminal_cursor(0);
        keyboard_wake_reader();
        return;
    }

    if (ch == '\b' && suffix == line_length()) return;
    if (ch != '\b' && (keyboard_buffer.head + 2) % KEYBOARD_BUFFER_SIZE == keyboard_buffer.tail)
        return;
    // Preserve the suffix across ring wrap, then redraw only the edited span.
    char tail[KEYBOARD_BUFFER_SIZE];
    unsigned start = (keyboard_buffer.head + KEYBOARD_BUFFER_SIZE - suffix)
                     % KEYBOARD_BUFFER_SIZE;
    for (unsigned i = 0; i < suffix; ++i) {
        tail[i] = keyboard_buffer.data[(start + i) % KEYBOARD_BUFFER_SIZE];
        terminal_putchar('\b');
    }
    keyboard_buffer.head = start;
    if (ch == '\b') {
        keyboard_buffer.head = (start + KEYBOARD_BUFFER_SIZE - 1) % KEYBOARD_BUFFER_SIZE;
        terminal_putchar(ch);
    } else if (keyboard_buffer_push(ch)) {
        terminal_putchar(ch);
    }
    for (unsigned i = 0; i < suffix; ++i) {
        keyboard_buffer_push(tail[i]);
        terminal_putchar(tail[i]);
    }
    terminal_cursor(suffix);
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
    static bool extended;
    if (scancode == 0xe0) {
        extended = true;
        return;
    }
    if (extended) {
        extended = false;
        if (scancode == 0x4b || scancode == 0x4d) {
            move_cursor(scancode);
            return;
        }
        if (scancode == 0x48 || scancode == 0x50) {
            recall_line(scancode == 0x48);
            return;
        }
    }
    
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
            
        case KEY_ESC:
            break;
            
        default:
            if (!key_released && !keyboard_state.ctrl_pressed && !keyboard_state.alt_pressed) {
                char ascii = keyboard_scancode_to_ascii(scancode, keyboard_state.shift_pressed);
                if (ascii)
                    keyboard_accept_input(ascii);
            }
            break;
    }
}
