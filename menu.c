typedef unsigned int u32;
typedef unsigned short u16;
typedef unsigned char u8;
#define REG(a) (*(volatile u32 *)(a))
#define ITEMS 9
#define OPEN   REG(0x80001640)
#define PREV   REG(0x80001644)
#define CURSOR REG(0x80001648)
#define ON     REG(0x8000164C)
#define LASTFB REG(0x80001650)
#define MAGIC  REG(0x80001654)
#define SAVE   ((volatile u32 *)0x80001680)

static const struct { u32 code, val; } codes[] = {
    {0x04581428, 0x41A2005C},
    {0x04856094, 0x48000050},
    {0x0422EAD4, 0x60000000},
    {0x02534FA8, 0x00004800},
    {0x045DE090, 0x38000000},
    {0x04553918, 0x3880000A},
    {0x0484F55C, 0x48000044},
    {0x048600FC, 0x38600000},
    {0x046BF680, 0x3BC00001},
    {0x047F0BD4, 0x3800006A},
    {0x0485BF80, 0x38000000},
    {0x0087A31B, 0x00000007},
};
#define CODES (sizeof(codes) / sizeof(codes[0]))
static const u8 owner[] = {0,1,2,3,4,4,4,4,5,6,7,8};

static void sync_code(u32 a) {
    __asm__ volatile("dcbst 0,%0; sync; icbi 0,%0; sync; isync" :: "r"(a) : "memory");
}
static u32 branch(u32 from, u32 to) {
    return 0x48000000 | ((to - from) & 0x03FFFFFC);
}
static void toggle(u32 item) {
    u32 on = !(ON & (1u << item));
    for (u32 i = 0; i < CODES; i++) {
        if (owner[i] != item) continue;
        u32 a = 0x80000000 | (codes[i].code & 0x01FFFFFF);
        u32 type = codes[i].code >> 25;        /* 0=8bit 1=16bit 2=32bit */
        u32 v = on ? codes[i].val : SAVE[i];
        if (type == 0) {
            if (on) SAVE[i] = *(volatile u8 *)a;
            *(volatile u8 *)a = v;
        } else if (type == 1) {
            if (on) SAVE[i] = *(volatile u16 *)a;
            *(volatile u16 *)a = v;
        } else {
            if (on) SAVE[i] = REG(a);
            REG(a) = v;
        }
        sync_code(a);
    }
    ON ^= 1u << item;
}

#define REAL   REG(0x80001658)          /* 消す前のPlayer1のボタン */
#define KPADREAD 0x801972A0             /* 日本版のKPADRead */
typedef int (*kpad_fn)(int, volatile u32 *, int);

/* KPADReadの代わりに呼ばれる。メニュー中はゲームに渡すボタンを消す */
static int kpad(int chan, volatile u32 *buf, int len) {
    int n = ((kpad_fn)0x80001670)(chan, buf, len);
    if (n > 0) {
        if (chan == 0) REAL = buf[0];
        if (OPEN) buf[0] = buf[1] = buf[2] = 0;   /* 押下・押した瞬間・離した瞬間 */
    }
    return n;
}

static void hook_kpad(void) {
    u32 first = REG(KPADREAD);
    if ((first >> 16) != 0x9421) return;   /* 関数の先頭でなければ触らない */
    REG(0x80001670) = first;
    REG(0x80001674) = branch(0x80001674, KPADREAD + 4);
    sync_code(0x80001670);
    sync_code(0x80001674);
    REG(KPADREAD) = branch(KPADREAD, (u32)kpad);
    sync_code(KPADREAD);
}

void frame(u32 hook) {
    if (MAGIC != 0x4D454E55) {
        OPEN = PREV = CURSOR = ON = LASTFB = REAL = 0;
        MAGIC = 0x4D454E55;
    }
    hook_kpad();
    u32 pad = (REG(KPADREAD) >> 26) == 18 ? REAL : *(volatile u16 *)0x80345162;
    u32 down = pad & ~PREV;
    PREV = pad;
    if (down & 0x1000) OPEN = !OPEN;                              /* - */
    if (OPEN) {
        if (down & 0x0008) CURSOR = (CURSOR + ITEMS - 1) % ITEMS; /* up */
        if (down & 0x0004) CURSOR = (CURSOR + 1) % ITEMS;         /* down */
        if (down & 0x0800) toggle(CURSOR);                        /* A */
    }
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

static const u16 font[26] = {0x2BED,0x6BAE,0x3923,0x6B6E,0x79A7,0x79A4,0x396B,0x5BED,0x7497,0x126A,0x5BAD,0x4927,0x5FED,0x6B6D,0x2B6A,0x6BA4,0x2B73,0x6BAD,0x388E,0x7492,0x5B6F,0x5B6A,0x5BFD,0x5AAD,0x5A92,0x72A7};
static const char names[ITEMS][12] = {"NO INK","EARLY PAUSE","SHINY","NO LAKITU","BATTLE CARS","CANNON","NAME TAG","ALL TIMES","COIN WALL"};
/* 色は 0xYYUUVV */
#define BG     0x1E9673
#define TITLE  0xD21092
#define SELECT 0x50C864
#define WHITE  0xEB8080
#define GRAY   0x788080
#define GREEN  0x913622
#define BLACK  0x108080

static void pixel(volatile u16 *fb, int x, int y, u32 c) {
    fb[y * 608 + x] = (u16)(((c >> 8) & 0xFF00) | ((x & 1) ? (c & 0xFF) : ((c >> 8) & 0xFF)));
}
static void rect(volatile u16 *fb, int x0, int y0, int w, int h, u32 c) {
    /* x0 と w は偶数。2ドットまとめて書いて速くする */
    u32 y8 = c >> 16, uu = (c >> 8) & 0xFF, vv = c & 0xFF;
    u32 two = (y8 << 24) | (uu << 16) | (y8 << 8) | vv;
    for (int y = y0; y < y0 + h; y++)
        for (int x = x0; x < x0 + w; x += 2)
            *(volatile u32 *)&fb[y * 608 + x] = two;
}
static void text(volatile u16 *fb, const char *s, int len, int x0, int y0, u32 c) {
    for (int i = 0; i < len && s[i]; i++) {
        if (s[i] < 'A' || s[i] > 'Z') continue;
        u32 g = font[s[i] - 'A'];
        for (int y = 0; y < 15; y++)
            for (int x = 0; x < 9; x++)
                if ((g >> (14 - (y / 3 * 3 + x / 3))) & 1)
                    pixel(fb, x0 + i * 12 + x, y0 + y, c);
    }
}

void draw(u32 dest) {
    u32 last = LASTFB;
    LASTFB = dest;
    if (!OPEN || !last) return;
    volatile u16 *fb = (volatile u16 *)last;
    const int left = 48, top = 150, w = 256, h = 58 + ITEMS * 20;

    rect(fb, left - 4, top - 4, w + 8, h + 8, WHITE);            /* 枠 */
    rect(fb, left, top, w, h, BG);
    rect(fb, left, top, w, 28, TITLE);
    text(fb, "MKW MOD MENU", 12, left + 56, top + 7, BLACK);

    for (u32 i = 0; i < ITEMS; i++) {
        int y = top + 34 + i * 20;
        int on = (ON >> i) & 1;
        if (i == CURSOR) rect(fb, left + 6, y - 2, w - 12, 19, SELECT);
        text(fb, names[i], 12, left + 16, y, WHITE);
        rect(fb, left + 200, y - 1, 42, 17, on ? GREEN : GRAY);  /* ON/OFFボタン */
        text(fb, on ? "ON" : "OFF", 3, left + (on ? 209 : 203), y, BLACK);
    }
    text(fb, "A SELECT", 8, left + 80, top + h - 19, GRAY);

    for (int y = top - 4; y < top + h + 4; y++)
        for (int x = left - 16; x < left + w + 16; x += 16)
            __asm__ volatile("dcbf 0,%0" :: "r"(&fb[y * 608 + x]) : "memory");
}
