typedef unsigned char u8;
typedef unsigned short u16;
static inline void out(unsigned port, u8 value) {
    __asm__ volatile("outb %0,%w1" :: "a"(value), "Nd"(port));
}
static void print(const char *s) {
    while (*s) out(0xe9, *s++);
}

__attribute__((section(".entry")))
void start(void) {
    extern u8 bss_start[], bss_end[];
    for (volatile u8 *p = bss_start; p < bss_end; ++p) *p = 0;
    print("Welcome to New Age OS\nKernel initialized successfully.\n");
    for (;;) __asm__ volatile("hlt");
}
