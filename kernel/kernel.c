typedef unsigned char u8;
typedef unsigned short u16;
static inline void out(unsigned port, u8 value) {
    __asm__ volatile("outb %0,%w1" :: "a"(value), "Nd"(port));
}
static volatile u16 *const screen = (u16 *)0xb8000;
static unsigned cursor;
static void clear(void) {
    for (unsigned i = 0; i < 2000; ++i) screen[i] = 0x0720;
    cursor = 0;
}
static void put(char c) {
    out(0xe9, c);
    if (c == '\n') cursor += 80 - cursor % 80;
    else if (c == '\b') {
        if (cursor) screen[--cursor] = 0x0720;
    } else screen[cursor++] = 0x0f00 | (u8)c;
    if (cursor >= 2000) {
        for (unsigned i = 0; i < 1920; ++i) screen[i] = screen[i + 80];
        for (unsigned i = 1920; i < 2000; ++i) screen[i] = 0x0720;
        cursor -= 80;
    }
    out(0x3d4, 14); out(0x3d5, cursor >> 8);
    out(0x3d4, 15); out(0x3d5, cursor);
}
static void print(const char *s) {
    while (*s) put(*s++);
}

__attribute__((section(".entry")))
void start(void) {
    extern u8 bss_start[], bss_end[];
    for (volatile u8 *p = bss_start; p < bss_end; ++p) *p = 0;
    clear();
    print("Welcome to New Age OS\nKernel initialized successfully.\n");
    for (;;) __asm__ volatile("hlt");
}
