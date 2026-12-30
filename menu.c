typedef unsigned int u32;
typedef unsigned short u16;

static void glyph(volatile u16 *fb, u32 bits, int x0) {
    for (int y = 0; y < 40; y++)
        for (int x = 0; x < 40; x++) {
            int on = (bits >> (24 - (y / 8 * 5 + x / 8))) & 1;
            fb[(y + 60) * 608 + x + x0] = on ? 0xEB80 : 0x1080;
        }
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

    glyph(fb, 0b1000111011101011000110001, 60);  /* M */
    glyph(fb, 0b1111110000111101000011111, 108); /* E */
    glyph(fb, 0b1000111001101011001110001, 156); /* N */
    glyph(fb, 0b1000110001100011000101110, 204); /* U */
}
