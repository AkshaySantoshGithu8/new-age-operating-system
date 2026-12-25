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
#include "interrupts.h"

static char key(u8 code) {
    static const char keys[128] = {
        [2]='1','2','3','4','5','6','7','8','9','0','-','=','\b',
        [16]='q','w','e','r','t','y','u','i','o','p',
        [28]='\n',[30]='a','s','d','f','g','h','j','k','l',
        [44]='z','x','c','v','b','n','m',',','.','/',[57]=' '
    };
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
    struct input event = next_input();
    char c = key(event.byte);
    if (c && tail - head < sizeof queue) queue[tail++ % sizeof queue] = c;
}
static void consume(char c);
static void terminal(void) {
    if (head != tail) consume(queue[head++ % sizeof queue]);
}
static void schedule(void) {
    static void (*const tasks[])(void) = {keyboard, terminal};
    static unsigned next;
    tasks[next]();
    next = (next + 1) % 2;
}

// One sector on the primary IDE slave. Eight fixed-size text files.
struct file { char name[12], text[52]; };
static union { struct file files[8]; u16 words[256]; } volume;
static int ready(unsigned mask) {
    for (unsigned n = 0; n < 100000; n++) {
        u8 s = in(0x1f7);
        if (s & 0x80) continue;
        if (s & 0x21) return 0;
        if ((s & mask) == mask) return 1;
    }
    return 0;
}
static unsigned reads, writes;
static int transfer(int write) {
    if (write) writes++; else reads++;
    out(0x1f6, 0xf0);
    for (int i = 0; i < 4; ++i) in(0x3f6);
    if (!ready(0x40)) return 0;
    out(0x1f2, 1);
    out(0x1f3, 0); out(0x1f4, 0); out(0x1f5, 0);
    out(0x1f7, write ? 0x30 : 0x20);
    if (!ready(8)) return 0;
    for (unsigned i = 0; i < 256; i++) {
        if (write) __asm__ volatile("outw %0,%w1" :: "a"(volume.words[i]), "d"(0x1f0));
        else __asm__ volatile("inw %w1,%0" : "=a"(volume.words[i]) : "d"(0x1f0));
    }
    if (write) {
        if (!ready(0x40)) return 0;
        out(0x1f7, 0xe7);
        return ready(0x40);
    }
    for (unsigned i = 0; i < 8; i++) {
        volume.files[i].name[11] = 0;
        volume.files[i].text[51] = 0;
    }
    return 1;
}

static int same(const char *a, const char *b) {
    while (*a && *a == *b) { a++; b++; }
    return *a == *b;
}
static char *split(char *s) {
    while (*s && *s != ' ') s++;
    if (*s) *s++ = 0;
    return s;
}
static int copy(char *dest, const char *src, unsigned size) {
    for (unsigned i = 0; i < size; i++) {
        dest[i] = src[i];
        if (!src[i]) return 1;
    }
    return 0;
}
static void number(unsigned long n) {
    if (n >= 10) number(n / 10);
    put('0' + n % 10);
}
static void inspect(void) {
    unsigned pages = 0;
    for (unsigned bits = used; bits; bits >>= 1) pages += bits & 1;
    print("IRQ1 -> keyboard task -> queue -> terminal task\n");
    print("Keyboard IRQs: "); number(keyboard_irqs);
    print("   Idle halts: "); number(sleeps);
    print("   Dropped bytes: "); number(dropped); put('\n');
    print("Keys consumed: "); number(head);
    print("   Queued: "); number(tail-head);
    print("\nPages in use: "); number(pages);
    print("/32 (4096 bytes each)\nIDE requests: reads="); number(reads);
    print(" writes="); number(writes); put('\n');
}
static void command(char *line) {
    char *name = split(line), *text = split(name);
    if (same(line, "help")) print("bench tasks uptime inspect clear ls read NAME write NAME TEXT off\n");
    else if (same(line, "bench")) {
        print(benchmark() ? "Started two workers for 3 seconds\n" : "Already running\n");
    } else if (same(line, "tasks")) {
        print(running ? "Workers running" : "Workers idle");
        print("   Switches: "); number(switches); put('\n');
        for (unsigned id = 1; id < TASKS; id++) {
            print("Worker "); number(id);
            print("   Slices: "); number(slices[id]);
            print("   Iterations: "); number(iterations[id]); put('\n');
        }
    } else if (same(line, "uptime")) {
        unsigned long now = ticks;
        print("Uptime: "); number(now / TICK_HZ);
        print(" s   Ticks: "); number(now); put('\n');
    }
    else if (same(line, "inspect")) inspect();
    else if (same(line, "clear")) clear();
    else if (same(line, "off")) __asm__ volatile("outw %0,%w1" :: "a"((u16)0x2000), "d"(0x604));
    else if (!transfer(0)) print("Disk error\n");
    else if (same(line, "ls")) {
        for (unsigned i = 0; i < 8; i++)
            if (*volume.files[i].name) { print(volume.files[i].name); put('\n'); }
    } else if (*name && (same(line,"read") || same(line,"write"))) {
        struct file *found = 0, *empty = 0;
        for (unsigned i = 0; i < 8; i++) {
            struct file *f = &volume.files[i];
            if (!*f->name && !empty) empty = f;
            if (same(name,f->name)) found = f;
        }
        if (same(line,"read")) {
            print(found ? found->text : "Missing file"); put('\n');
        } else {
            struct file *f = found ? found : empty;
            if (!f) print("Disk full\n");
            else if (!copy(f->name,name,12) || !copy(f->text,text,52)) print("Too long\n");
            else print(transfer(1) ? "Saved\n" : "Write failed\n");
        }
    } else print("Try help\n");
}
static void consume(char c) {
    static char *line;
    static unsigned length;
    if (!line) line = (char *)allocate();
    if (c == '\n') {
        put(c);
        line[length] = 0;
        if (length) command(line);
        length = 0;
        print("> ");
    } else if (c == '\b') {
        if (length) { length--; put(c); }
    } else if (length < 100) {
        line[length++] = c;
        put(c);
    }
}

#include "desktop.h"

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
    print(transfer(0) ? "Disk ready\n" : "Disk unavailable\n");
    int graphics = *(volatile u8 *)0x4000;
    interrupts(graphics);
    if (graphics) desktop();
    print("Type help\n> ");
    for (;;) {
        schedule();
    }
}
