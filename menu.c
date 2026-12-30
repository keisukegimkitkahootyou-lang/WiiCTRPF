typedef unsigned int u32;
typedef unsigned short u16;

static void hex(volatile u16 *fb, u32 v, int x0, int y0) {
    volatile u16 f[16];
    f[0]=0x7B6F; f[1]=0x2C97; f[2]=0x73E7; f[3]=0x73CF;
    f[4]=0x5BC9; f[5]=0x79CF; f[6]=0x79EF; f[7]=0x7249;
    f[8]=0x7BEF; f[9]=0x7BCF; f[10]=0x7BED; f[11]=0x6BAE;
    f[12]=0x7927; f[13]=0x6B6E; f[14]=0x79E7; f[15]=0x79E4;
    for (int d = 0; d < 8; d++) {
        u32 g = f[(v >> (28 - d * 4)) & 15];
        for (int y = 0; y < 20; y++)
            for (int x = 0; x < 12; x++)
                if ((g >> (14 - (y / 4 * 3 + x / 4))) & 1)
                    fb[(y0 + y) * 608 + x0 + d * 16 + x] = 0xEB80;
    }
}

void frame(void) {
    u32 now = *(volatile u16 *)0x80345162 & 0x1000;
    volatile u32 *open = (u32 *)0x80001640;
    volatile u32 *prev = (u32 *)0x80001644;
    if (now && !*prev) *open = !(*open & 1);
    *prev = now;
    if (!(*open & 1)) return;

    volatile u32 *res = (u32 *)0x80001650;
    if (res[0] != 0x46494E44) {
        u32 n = 0, start = 0x80004000, a = 0, b = 0;
        for (u32 p = 0x80004000; p < 0x80244000; p += 4) {
            u32 i = *(volatile u32 *)p;
            if ((i & 0xFC1FFFFF) == 0x3800004B) a = 1;
            if ((i & 0xFC1FFFFF) == 0x38000052) b = 1;
            if (i == 0x4E800020) {
                if (a && b && n < 6) {
                    res[2 + n * 2] = start;
                    res[3 + n * 2] = p + 4 - start;
                    n++;
                }
                start = p + 4;
                a = b = 0;
            }
        }
        res[1] = n;
        res[0] = 0x46494E44;
    }

    u32 reg = *(volatile u32 *)0xCC00201C;
    u32 addr = reg & 0x00FFFFFF;
    if (reg & 0x10000000) addr <<= 5;
    if (!addr) return;
    volatile u16 *fb = (u16 *)(addr | 0x80000000);

    for (int y = 180; y < 400; y++)
        for (int x = 64; x < 384; x++)
            fb[y * 608 + x] = 0x1080;

    hex(fb, res[1], 80, 190);
    for (u32 k = 0; k < res[1] && k < 6; k++) {
        hex(fb, res[2 + k * 2], 80, 220 + k * 28);
        hex(fb, res[3 + k * 2], 230, 220 + k * 28);
    }

    for (int y = 180; y < 400; y++)
        for (int x = 64; x < 384; x += 16)
            __asm__ volatile("dcbf 0,%0" :: "r"(&fb[y * 608 + x]) : "memory");
}
