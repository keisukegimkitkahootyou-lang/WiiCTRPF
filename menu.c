typedef unsigned int u32;
typedef unsigned short u16;
typedef unsigned char u8;
#define REG(a) (*(volatile u32 *)(a))

static void sync_code(u32 a) {
    __asm__ volatile("dcbst 0,%0; sync; icbi 0,%0; sync; isync" :: "r"(a) : "memory");
}
static u32 branch(u32 from, u32 to) {
    return 0x48000000 | ((to - from) & 0x03FFFFFC);
}

void frame(u32 hook) {
    u32 now = *(volatile u16 *)0x80345162 & 0x1000;
    if (now && !REG(0x80001644)) REG(0x80001640) = !(REG(0x80001640) & 1);
    REG(0x80001644) = now;

    u32 cur = REG(0x8016FB58);
    if (cur && (cur >> 26) != 18) {
        REG(0x80001660) = cur;
        REG(0x80001664) = branch(0x80001664, 0x8016FB5C);
        sync_code(0x80001660);
        sync_code(0x80001664);
        REG(0x8016FB58) = branch(0x8016FB58, hook);
        sync_code(0x8016FB58);
    }
}

static void px(int x, int y, u32 c) {
    REG(0xC8000000 | (y << 12) | (x << 2)) = c;
}
static void box(int x0, int y0, int w, int h, u32 c) {
    for (int y = y0; y < y0 + h; y++)
        for (int x = x0; x < x0 + w; x++) px(x, y, c);
}
static void ch(u32 g, int x0, int y0) {
    for (int y = 0; y < 18; y++)
        for (int x = 0; x < 15; x++)
            if ((g >> (29 - (y / 3 * 5 + x / 3))) & 1)
                px(x0 + x, y0 + y, 0xFFFFFFFF);
}

void draw(void) {
    if (!(REG(0x80001640) & 1)) return;

    /* GPUが描き終わるのを待つ */
    u16 tok = 0xB000 | (++REG(0x80001648) & 0xFFF);
    *(volatile u8 *)0xCC008000 = 0x61;
    REG(0xCC008000) = 0x48000000 | tok;
    for (int i = 0; i < 8; i++) REG(0xCC008000) = 0;
    __asm__ volatile("sync");
    for (int i = 0; i < 400000; i++)
        if (*(volatile u16 *)0xCC00100E == tok) break;

    box(60, 80, 240, 140, 0xFFFFCC00);  /* 枠 */
    box(63, 83, 234, 134, 0xFF101018);  /* 中 */
    box(63, 115, 234, 2, 0xFFFFCC00);

    ch(0b011101000110000100001000101110, 80, 90);   /* C */
    ch(0b111110010000100001000010000100, 98, 90);   /* T */
    ch(0b111101000111110101001001010001, 116, 90);  /* R */
    ch(0b111101000110001111101000010000, 134, 90);  /* P */
    ch(0b111111000011110100001000010000, 152, 90);  /* F */
    ch(0b111111000011110100001000010000, 80, 135);  /* F */
    ch(0b100001000010000100001000011111, 98, 135);  /* L */
    ch(0b100010101000100001000010000100, 116, 135); /* Y */
}
