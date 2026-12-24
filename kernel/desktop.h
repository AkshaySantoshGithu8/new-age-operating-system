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
    out(0xe9,'1'+selected);
}
static void desktop(void) {
    draw(0);
    for (;;) {
        char c = key();
        if (c >= '1' && c <= '8') draw(c-'1');
        if (c == 'q') command("off");
    }
}
