typedef unsigned int u32;
typedef unsigned short u16;

static void text(volatile u16 *fb, u32 g, int x0, int y0) {
    for (int y = 0; y < 18; y++)
        for (int x = 0; x < 15; x++)
            if ((g >> (29 - (y / 3 * 5 + x / 3))) & 1)
                fb[(y0 + y) * 608 + x0 + x] = 0xEB80;
}

void frame(void) {
    u32 now = *(volatile u16 *)0x80345162 & 0x1000; /* －ボタン */
    volatile u32 *open = (u32 *)0x80001640;
    volatile u32 *prev = (u32 *)0x80001644;
    if (now && !*prev) *open = !(*open & 1);
    *prev = now;
    if (!(*open & 1)) return;

    u32 reg = *(volatile u32 *)0xCC00201C;
    u32 addr = reg & 0x00FFFFFF;
    if (reg & 0x10000000) addr <<= 5;
    if (!addr) return;
    volatile u16 *fb = (u16 *)(addr | 0xC0000000);

    for (int y = 0; y < 160; y++)
        for (int x = 0; x < 240; x++) {
            volatile u16 *p = &fb[(y + 50) * 608 + x + 40];
            if (x < 2 || x > 237 || y < 2 || y > 157 || (y > 36 && y < 39))
                *p = 0xEB80;                      /* 枠線 */
            else
                *p = ((*p >> 10) << 8) | 0x80;    /* 半透明の黒 */
        }

    text(fb, 0b011101000110000100001000101110, 60, 60);   /* C */
    text(fb, 0b111110010000100001000010000100, 78, 60);   /* T */
    text(fb, 0b111101000111110101001001010001, 96, 60);   /* R */
    text(fb, 0b111101000110001111101000010000, 114, 60);  /* P */
    text(fb, 0b111111000011110100001000010000, 132, 60);  /* F */

    text(fb, 0b111111000011110100001000010000, 70, 100);  /* F */
    text(fb, 0b100001000010000100001000011111, 88, 100);  /* L */
    text(fb, 0b100010101000100001000010000100, 106, 100); /* Y */

    text(fb, 0b011101000110000100001000101110, 70, 130);  /* C */
    text(fb, 0b111101000110001111101000010000, 88, 130);  /* P */
    text(fb, 0b100011000110001100011000101110, 106, 130); /* U */
}
