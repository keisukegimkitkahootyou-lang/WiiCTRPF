typedef unsigned int u32;
typedef unsigned short u16;
#define TOP 260

static void text(volatile u16 *fb, u32 g, int x0, int y0) {
    for (int y = 0; y < 18; y++)
        for (int x = 0; x < 15; x++)
            if ((g >> (29 - (y / 3 * 5 + x / 3))) & 1)
                fb[(y0 + y) * 608 + x0 + x] = 0xEB80;
}

void frame(void) {
    u32 now = *(volatile u16 *)0x80345162 & 0x1000;
    volatile u32 *open = (u32 *)0x80001640;
    volatile u32 *prev = (u32 *)0x80001644;
    if (now && !*prev) *open = !(*open & 1);
    *prev = now;
    if (!(*open & 1)) return;

    u32 reg = *(volatile u32 *)0xCC00201C;
    u32 addr = reg & 0x00FFFFFF;
    if (reg & 0x10000000) addr <<= 5;
    if (!addr) return;
    volatile u16 *fb = (u16 *)(addr | 0x80000000);

    for (int y = TOP; y < TOP + 100; y++)
        for (int x = 64; x < 256; x++)
            fb[y * 608 + x] = 0x1080;

    text(fb, 0b011101000110000100001000101110, 80, TOP + 10);   /* C */
    text(fb, 0b111110010000100001000010000100, 98, TOP + 10);   /* T */
    text(fb, 0b111101000111110101001001010001, 116, TOP + 10);  /* R */
    text(fb, 0b111101000110001111101000010000, 134, TOP + 10);  /* P */
    text(fb, 0b111111000011110100001000010000, 152, TOP + 10);  /* F */
    text(fb, 0b111111000011110100001000010000, 80, TOP + 50);   /* F */
    text(fb, 0b100001000010000100001000011111, 98, TOP + 50);   /* L */
    text(fb, 0b100010101000100001000010000100, 116, TOP + 50);  /* Y */

    for (int y = TOP; y < TOP + 100; y++)
        for (int x = 64; x < 256; x += 16)
            __asm__ volatile("dcbf 0,%0" :: "r"(&fb[y * 608 + x]) : "memory");
}
