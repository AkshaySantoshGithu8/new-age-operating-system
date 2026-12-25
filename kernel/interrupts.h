// Single CPU. Interrupt gates disable nested IRQs while a handler runs.
struct gate {
    u16 low, selector;
    u8 ist, flags;
    u16 middle;
    unsigned high, reserved;
} __attribute__((packed));
static struct gate idt[256] __attribute__((aligned(16)));

static void install_gate(unsigned vector, unsigned long address) {
    idt[vector] = (struct gate){address, 8, 0, 0x8e, address >> 16, address >> 32, 0};
}

struct input { u8 byte, mouse; };
static volatile struct input events[256];
static volatile unsigned produced, dropped, keyboard_irqs, mouse_irqs;
static volatile unsigned consumed;
static unsigned sleeps;

static void capture(void) {
    u8 status = in(0x64);
    if (!(status & 1)) return;
    u8 byte = in(0x60);
    if (produced - consumed == 256) {
        dropped++;
        return;
    }
    events[produced % 256] = (struct input){byte, status & 32};
    produced++;
}

struct frame;
enum { TICK_HZ = 100 };
static volatile unsigned long ticks;
__attribute__((interrupt)) static void timer_irq(struct frame *unused) {
    (void)unused;
    ticks++;
    out(0x20, 0x20);
}
__attribute__((interrupt)) static void keyboard_irq(struct frame *unused) {
    (void)unused;
    keyboard_irqs++;
    capture();
    out(0x20, 0x20);
}
__attribute__((interrupt)) static void mouse_irq(struct frame *unused) {
    (void)unused;
    mouse_irqs++;
    capture();
    out(0xa0, 0x20); // Acknowledge slave first, then master.
    out(0x20, 0x20);
}

// Only startup uses bounded waits for PS/2 command responses.
static void failure(void) {
    print("Interrupt setup failed\n");
    for (;;) __asm__ volatile("cli; hlt");
}
static void send(unsigned port, u8 value) {
    for (unsigned i = 0; i < 100000; i++) {
        if (!(in(0x64) & 2)) { out(port, value); return; }
    }
    failure();
}
static u8 response(void) {
    for (unsigned i = 0; i < 100000; i++)
        if (in(0x64) & 1) return in(0x60);
    failure();
    return 0;
}
static void interrupts(int mouse) {
    install_gate(32, (unsigned long)timer_irq);
    install_gate(33, (unsigned long)keyboard_irq);
    install_gate(44, (unsigned long)mouse_irq);
    const struct { u16 limit; unsigned long base; } __attribute__((packed))
        table = {sizeof idt - 1, (unsigned long)idt};
    __asm__ volatile("lidt %0" :: "m"(table) : "memory");

    // Move the PIC vectors above CPU exceptions. IRQ2 cascades to the slave.
    out(0x20, 0x11); out(0xa0, 0x11);
    out(0x21, 32);   out(0xa1, 40);
    out(0x21, 4);    out(0xa1, 2);
    out(0x21, 1);    out(0xa1, 1);
    out(0x21, 0xff); out(0xa1, 0xff);

    send(0x64, 0xad);
    send(0x64, 0xa7);
    for (unsigned i = 0; i < 256 && (in(0x64) & 1); i++) in(0x60);
    send(0x64, 0x20);
    u8 config = response();
    send(0x64, 0x60);
    send(0x60, (config & ~3) | (mouse ? 3 : 1));
    if (mouse) {
        send(0x64, 0xa8);
        send(0x64, 0xd4);
        send(0x60, 0xf4);
        if (response() != 0xfa) failure();
    }
    send(0x64, 0xae);
    out(0xa1, mouse ? 0xef : 0xff);
    // PIT channel 0, periodic rate generator, low byte first.
    const u16 divisor = (1193182 + TICK_HZ / 2) / TICK_HZ;
    out(0x43, 0x34);
    out(0x40, divisor & 255);
    out(0x40, divisor >> 8);
    out(0x21, mouse ? 0xf8 : 0xfc);
    __asm__ volatile("sti" ::: "memory");
}

static struct input next_input(void) {
    for (;;) {
        __asm__ volatile("cli" ::: "memory");
        if (consumed != produced) {
            struct input event = events[consumed++ % 256];
            __asm__ volatile("sti" ::: "memory");
            return event;
        }
        sleeps++;
        // STI delays interrupt delivery through HLT, closing the lost-wakeup gap.
        __asm__ volatile("sti; hlt" ::: "memory");
    }
}
