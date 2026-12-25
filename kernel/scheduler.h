// Task zero owns all UI and disk access. The workers only update counters.
typedef unsigned long word;
enum { WORKERS = 2, TASKS = 1 + WORKERS };
static word stacks[WORKERS][1024] __attribute__((aligned(16)));
static word *saved[TASKS];
static volatile unsigned current, switches;
static volatile word deadline, iterations[TASKS], slices[TASKS];
static volatile int running;
extern void timer_irq(void);

// Called with interrupts disabled on the interrupted task's stack.
word *timer_switch(word *frame) {
    ticks++;
    out(0x20, 0x20);
    saved[current] = frame;
    if (running && ticks >= deadline) running = 0;
    unsigned next = running ? (current + 1) % TASKS : 0;
    if (next != current) switches++;
    current = next;
    if (running) slices[next]++;
    return saved[next];
}

static void worker(void) {
    const unsigned id = current;
    // No yield or sleep. Only IRQ0 can return control to the shell.
    for (;;) iterations[id]++;
}

static int benchmark(void) {
    __asm__ volatile("cli" ::: "memory");
    if (running) {
        __asm__ volatile("sti" ::: "memory");
        return 0;
    }
    switches = 0;
    for (unsigned id = 1; id < TASKS; id++) {
        iterations[id] = slices[id] = 0;
        // Leave a return slot for the x86-64 C ABI. Workers never return.
        word *top = &stacks[id-1][1023];
        word *frame = top - 20;
        for (unsigned r = 0; r < 15; r++) frame[r] = 0;
        frame[15] = (word)worker;
        frame[16] = 8;          // Kernel code selector
        frame[17] = 0x202;      // Enable interrupts on entry
        frame[18] = (word)top;
        frame[19] = 16;         // Kernel data selector
        saved[id] = frame;
    }
    deadline = ticks + 3 * TICK_HZ;
    running = 1;
    __asm__ volatile("sti" ::: "memory");
    return 1;
}
