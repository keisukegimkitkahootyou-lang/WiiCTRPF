typedef unsigned int u32;
typedef unsigned short u16;
#define REG(a) (*(volatile u32 *)(a))
#define TOP 260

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
        u32 a = *(volatile u16 *)0x80345162 & 0x0800;
    if (a && !REG(0x80001648) && (REG(0x80001640) & 1))
        *(volatile u16 *)0x80001630 ^= 1;
    REG(0x80001648) = a;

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

static void ch(volatile u16 *fb, u32 g, int x0, int y0) {
    for (int y = 0; y < 18; y++)
        for (int x = 0; x < 15; x++)
            if ((g >> (29 - (y / 3 * 5 + x / 3))) & 1)
                fb[(y0 + y) * 608 + x0 + x] = 0xEB80;
}

void draw(u32 dest) {
    u32 last = REG(0x80001650);   /* 1つ前に完成した画面 */
    REG(0x80001650) = dest;
    if (!(REG(0x80001640) & 1)) return;
    if (last < 0x80000000 || last >= 0x94000000 || (last & 31)) return;
    volatile u16 *fb = (u16 *)last;

    for (int y = TOP; y < TOP + 90; y++)
        for (int x = 64; x < 208; x++)
            fb[y * 608 + x] = 0x1080;

    ch(fb, 0b011101000110000100001000101110, 80, TOP + 14);   /* C */
    ch(fb, 0b111110010000100001000010000100, 98, TOP + 14);   /* T */
    ch(fb, 0b111101000111110101001001010001, 116, TOP + 14);  /* R */
    ch(fb, 0b111101000110001111101000010000, 134, TOP + 14);  /* P */
    ch(fb, 0b111111000011110100001000010000, 152, TOP + 14);  /* F */
    ch(fb, 0b111111000011110100001000010000, 80, TOP + 54);   /* F */
    ch(fb, 0b100001000010000100001000011111, 98, TOP + 54);   /* L */
    ch(fb, 0b100010101000100001000010000100, 116, TOP + 54);  /* Y */
        ch(fb, 0b011101000110001100011000101110, 144, TOP + 54); /* O */
    if (*(volatile u16 *)0x80001630 == 1)
        ch(fb, 0b100011100110101100111000110001, 162, TOP + 54); /* N */
    else {
        ch(fb, 0b111111000011110100001000010000, 162, TOP + 54);
        ch(fb, 0b111111000011110100001000010000, 180, TOP + 54);
    }

    for (int y = TOP; y < TOP + 90; y++)
        for (int x = 64; x < 208; x += 16)
            __asm__ volatile("dcbf 0,%0" :: "r"(&fb[y * 608 + x]) : "memory");
}
208
