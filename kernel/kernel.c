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

static inline u8 in(unsigned port) {
    u8 value;
    __asm__ volatile("inb %w1,%0" : "=a"(value) : "Nd"(port));
    return value;
}
// Poll the PS/2 controller for set 1 key presses.
static char key(void) {
    static const char keys[128] = {
        [2]='1','2','3','4','5','6','7','8','9','0','-','=','\b',
        [16]='q','w','e','r','t','y','u','i','o','p',
        [28]='\n',[30]='a','s','d','f','g','h','j','k','l',
        [44]='z','x','c','v','b','n','m',',','.','/',[57]=' '
    };
    if (!(in(0x64) & 1)) return 0;
    u8 code = in(0x60);
    return code < 128 ? keys[code] : 0;
}

// Reserve 32 pages within the identity-mapped 1-2 MiB region.
static unsigned used;
static u8 *allocate(void) {
    for (unsigned i = 0; i < 32; i++) {
        if (used & (1u << i)) continue;
        used |= 1u << i;
        u8 *page = (u8 *)(0x100000ul + i * 4096);
        for (unsigned j = 0; j < 4096; j++) page[j] = 0;
        return page;
    }
    return 0;
}
static void release(u8 *page) {
    unsigned long offset = (unsigned long)page - 0x100000;
    if (offset < 32 * 4096 && !(offset % 4096))
        used &= ~(1u << (offset / 4096));
}

// Each task does one small unit of work and returns voluntarily.
static char queue[64];
static unsigned head, tail;
static void keyboard(void) {
    char c = key();
    if (c && tail - head < sizeof queue) queue[tail++ % sizeof queue] = c;
}
static void terminal(void) {
    if (head != tail) put(queue[head++ % sizeof queue]);
}
static void schedule(void) {
    static void (*const tasks[])(void) = {keyboard, terminal};
    static unsigned next;
    tasks[next]();
    next = (next + 1) % 2;
}

__attribute__((section(".entry")))
void start(void) {
    extern u8 bss_start[], bss_end[];
    for (volatile u8 *p = bss_start; p < bss_end; ++p) *p = 0;
    clear();
    print("Welcome to New Age OS\nKernel initialized successfully.\n");
    u8 *first = allocate();
    first[0] = 42;
    release(first);
    u8 *again = allocate();
    if (first == again && !again[0]) print("Page reuse OK\n");
    release(again);
    print("Tasks: keyboard terminal\n");
    for (;;) {
        schedule();
    }
}
