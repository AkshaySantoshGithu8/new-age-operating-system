// BIOS mode 13h exposes one palette index per pixel.
static volatile u8 *const pixels = (u8 *)0xa0000;
static void box(int x, int y, int w, int h, u8 color) {
    for (int j = y; j < y+h; j++)
        for (int i = x; i < x+w; i++) pixels[j*320+i] = color;
}
static void label(int x, int y, const char *s, u8 color) {
    const u8 *font = (const u8 *)0x5000;
    while (*s && x <= 312) {
        unsigned glyph = (u8)*s++;
        for (int j = 0; j < 8; j++)
            for (int i = 0; i < 8; i++)
                if (font[glyph*8+j] & (128 >> i)) pixels[(y+j)*320+x+i] = color;
        x += 8;
    }
}
static void draw(unsigned selected) {
    box(0,0,320,200,1);
    label(12,8,"NEW AGE   /   FILES",15);
    box(12,26,296,146,7);
    box(14,28,292,16,3);
    label(20,32,"Notes",15);
    box(128,48,176,120,15);
    for (unsigned i = 0; i < 8; i++) {
        int y = 48 + i*15;
        char number[] = {'1'+i, 0};
        if (selected == i) box(16,y,108,14,1);
        label(18,y+3,number,selected == i ? 14 : 1);
        label(32,y+3,volume.files[i].name,selected == i ? 15 : 0);
    }
    struct file *f = &volume.files[selected];
    label(136,58,*f->name ? f->name : "Empty slot",1);
    for (int i = 0; i < 51 && f->text[i]; ++i) {
        char c[] = {f->text[i],0};
        label(136+i%20*8,82+i/20*12,c,0);
    }
    label(12,182,"1-8 Select    Q Power off",15);

}
static int clamp(int n, int max) {
    return n < 0 ? 0 : n > max ? max : n;
}
static void desktop(void) {
    int x = 60, y = 55;
    unsigned selected = 0, count = 0;
    u8 packet[3];
    out(0x64,0xa8); // Enable the PS/2 auxiliary port.
    out(0x64,0xd4);
    out(0x60,0xf4); // Start mouse reports.
    draw(0);
    box(x,y,4,4,12);
    out(0xe9,'1');
    for (;;) {
        u8 status = in(0x64);
        if (!(status & 1)) continue;
        if (status & 32) {
            u8 b = in(0x60);
            if (!count && (b == 0xfa || !(b & 8))) continue;
            packet[count++] = b;
            if (count < 3) continue;
            count = 0;
            x = clamp(x + (signed char)packet[1],316);
            y = clamp(y - (signed char)packet[2],196);
            if ((packet[0] & 1) && x >= 16 && x < 124 && y >= 48 && y < 168)
                selected = (y-48)/15;
        } else {
            char c = key();
            if (c == 'q') command("off");
            if (c < '1' || c > '8') continue;
            selected = c-'1';
        }
        draw(selected);
        box(x,y,4,4,12);
        out(0xe9,'1'+selected);
    }
}
