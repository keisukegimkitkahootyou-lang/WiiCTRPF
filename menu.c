typedef unsigned int u32;
typedef unsigned short u16;
typedef unsigned char u8;
#define REG(a) (*(volatile u32 *)(a))
#define ITEMS 9
#define OPEN   REG(0x80001640)
#define PREV   REG(0x80001644)
#define CAT    REG(0x80001648)          /* 選んでいるカテゴリ */
#define SUB    REG(0x8000165C)          /* 0=カテゴリ一覧、1以上=項目の位置+1 */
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

__attribute__((noinline)) static void sync_code(u32 a) {
    __asm__ volatile("dcbst 0,%0; sync; icbi 0,%0; sync; isync" :: "r"(a) : "memory");
}
static u32 branch(u32 from, u32 to) {
    return 0x48000000 | ((to - from) & 0x03FFFFFC);
}
__attribute__((noinline)) static void toggle(u32 item) {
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

__attribute__((noinline)) static void hook_kpad(void) {
    u32 first = REG(KPADREAD);
    if ((first >> 16) != 0x9421) return;   /* 関数の先頭でなければ触らない */
    REG(0x80001670) = first;
    REG(0x80001674) = branch(0x80001674, KPADREAD + 4);
    sync_code(0x80001670);
    sync_code(0x80001674);
    REG(KPADREAD) = branch(KPADREAD, (u32)kpad);
    sync_code(KPADREAD);
}

#define CATS 4
#define CPUCAT 3
static const u8 sizes[CATS] = {4, 3, 2, 12};
static const u8 items[CPUCAT][4] = {{0,5,8,1}, {2,4,3}, {6,7}};

/* CPU設定: 0=そのまま、1以上=番号+1 */
#define CHR ((volatile u8 *)0x800016C0)
#define VEH ((volatile u8 *)0x800016D0)
#define COL  REG(0x800016E0)            /* 0=キャラ 1=マシン */
#define HOLD REG(0x800016E4)            /* 押しっぱなしのフレーム数 */
#define RACEDATA REG(0x809BC788)        /* 日本版 */
/* キャラの重さ 0=軽 1=中 2=重。マシン番号を3で割った余りと合わせる */
static const u8 weight[24] = {1,0,2,2,0,0,0,1,0,2,1,2,0,0,0,1,1,1,1,2,1,2,2,2};

__attribute__((noinline)) static void apply_cpu(void) {
    u32 rd = RACEDATA;
    if ((rd >> 24) < 0x80 || (rd >> 24) > 0x93 || (rd & 3)) return;
    for (int i = 1; i < 12; i++) {
        u32 p = rd + 0xC18 + i * 0xF0;           /* メニュー側の設定 */
        if (!CHR[i] && !VEH[i]) continue;
        if (REG(p + 0x10) != 1) continue;        /* CPUだけ */
        u32 v = REG(p + 8), c = CHR[i] ? CHR[i] - 1u : REG(p + 0xC);
        if (c >= 24 || (!VEH[i] && v >= 36)) continue;
        u32 type = VEH[i] ? VEH[i] - 1u : v / 3;
        REG(p + 0xC) = c;
        REG(p + 8) = type * 3 + weight[c];
    }
}

/* row: 0=全員、1〜11=そのCPU。選んでいる列(COL)の値を変える */
__attribute__((noinline)) static void change_cpu(u32 row, int d) {
    volatile u8 *tbl = COL ? VEH : CHR;
    int count = (COL ? 12 : 24) + 1;
    u8 v = (tbl[row ? row : 1] + count + d) % count;
    for (int k = 1; k < 12; k++)
        if (!row || (u32)k == row) tbl[k] = v;
}

__attribute__((noinline)) static void reset_cpu(u32 row) {   /* そのままに戻す */
    for (int k = 1; k < 12; k++)
        if (!row || (u32)k == row) CHR[k] = VEH[k] = 0;
}

__attribute__((noinline)) static void random_cpu(void) {
    u32 r;
    __asm__ volatile("mftb %0" : "=r"(r));
    for (int k = 1; k < 12; k++) {
        r = r * 1103515245u + 12345u;
        CHR[k] = (r >> 16) % 24 + 1;
        VEH[k] = (r >> 8) % 12 + 1;
    }
}

void draw(u32 dest);
typedef void (*copy_fn)(u32, int);
#define MARK 0x01020304u

/* GXCopyDispの代わりに呼ばれる。コピーが終わるのを待ってから描く */
static void copy_hook(u32 dest, int clear) {
    if (!OPEN) { ((copy_fn)0x80001660)(dest, clear); return; }
    volatile u32 *mark = (volatile u32 *)dest + 440 * 304;   /* 画面の下の方 */
    mark[0] = MARK;
    __asm__ volatile("dcbf 0,%0; sync" :: "r"(mark) : "memory");
    ((copy_fn)0x80001660)(dest, clear);
    for (int i = 0; i < 8; i++) REG(0xCC008000) = 0;          /* 命令を送り切る */
    __asm__ volatile("sync");
    u32 t0, t;
    __asm__ volatile("mftb %0" : "=r"(t0));
    do {
        __asm__ volatile("dcbf 0,%0; sync" :: "r"(mark) : "memory");
        __asm__ volatile("mftb %0" : "=r"(t));
    } while (mark[0] == MARK && t - t0 < 600000);             /* 最大約10ms */
    draw(dest);
}

void frame(u32 hook) {
    if (MAGIC != 0x4D454E55) {
        OPEN = PREV = CAT = SUB = ON = LASTFB = REAL = 0;
        COL = HOLD = 0;
        for (int i = 0; i < 12; i++) CHR[i] = VEH[i] = 0;
        MAGIC = 0x4D454E55;
    }
    hook_kpad();
    u32 pad = (REG(KPADREAD) >> 26) == 18 ? REAL : *(volatile u16 *)0x80345162;
    u32 down = pad & ~PREV;
    /* 十字キーは押しっぱなしで連続移動 */
    HOLD = (!down && (pad & 0x000F) && (pad & 0x000F) == (PREV & 0x000F)) ? HOLD + 1 : 0;
    if (HOLD > 20 && !(HOLD & 3)) down |= pad & 0x000F;
    PREV = pad;
    if (down & 0x1000) OPEN = !OPEN;                              /* - */
    if (OPEN) {
        int step = (down & 0x0004) ? 1 : (down & 0x0008) ? -1 : 0;   /* 下 / 上 */
        if (!SUB) {                                                   /* タブ選択 */
            if (down & 0x0002) CAT = (CAT + 1) % CATS;                /* 右 */
            if (down & 0x0001) CAT = (CAT + CATS - 1) % CATS;         /* 左 */
            if (down & 0x0804) SUB = 1;                               /* A / 下 */
        } else if (step < 0 && SUB == 1) {
            SUB = 0;                                                  /* 一番上で上 */
        } else {
            u32 n = sizes[CAT];
            u32 rows = n;
            SUB = (SUB - 1 + rows + step) % rows + 1;
            int d = (down & 0x0002) ? 1 : (down & 0x0001) ? -1 : 0;  /* 右 / 左 */
            if (down & 0x0800) {
                if (CAT == CPUCAT) COL ^= 1;
                else toggle(items[CAT][SUB - 1]);
            }
            if (CAT == CPUCAT && SUB) {
                if (d) change_cpu(SUB - 1, d);
                if (down & 0x0200) reset_cpu(SUB - 1);                /* 1 */
                if (down & 0x0010) random_cpu();                      /* + */
            }
            if (down & 0x0400) SUB = 0;                               /* B */
        }
    }
    apply_cpu();
    u32 cur = REG(0x8016FB58);
    if (cur && (cur >> 26) != 18) {
        REG(0x80001660) = cur;
        REG(0x80001664) = branch(0x80001664, 0x8016FB5C);
        sync_code(0x80001660);
        sync_code(0x80001664);
        REG(0x8016FB58) = branch(0x8016FB58, (u32)copy_hook);
        (void)hook;
        sync_code(0x8016FB58);
    }
}

/* 12x12ドットのフォント(98文字)を4/3倍で表示する */
/* フォントは圧縮してある: 0=上の行と同じ, 10=よく使う行, 11=そのまま12ビット */
static const u16 font_top[32] = {0,64,1020,16,18,32,516,12,8,192,2046,256,30,96,128,2,48,24,136,512,264,14,504,528,520,112,272,144,776,26,1008,72};
static const u16 font_at[13] = {0,492,946,1296,1994,2723,3347,4015,4658,5295,5803,6525,7341};
static const u8 font_bits[] = {0,54,0,1,58,145,250,22,64,164,19,64,103,5,8,129,0,170,79,192,17,16,154,0,122,7,192,31,16,64,53,210,232,52,68,170,1,20,77,1,145,35,224,31,104,8,32,214,83,141,52,34,213,0,230,128,72,175,26,161,19,64,172,17,98,2,32,128,78,68,231,25,56,4,196,2,232,68,152,3,26,145,106,0,115,64,164,135,200,28,16,192,15,80,143,160,254,3,4,16,235,17,235,137,5,208,0,145,88,0,145,250,10,80,21,177,8,4,56,2,222,0,87,128,35,0,1,68,182,0,212,69,2,232,68,64,39,128,216,34,64,172,71,0,17,160,19,192,45,224,14,136,137,16,32,214,3,136,137,53,0,98,48,5,116,38,0,2,16,2,225,104,178,44,155,171,229,119,130,10,3,71,128,134,253,160,49,226,244,67,147,128,133,47,192,16,213,77,15,14,141,208,4,96,252,9,104,152,47,70,176,17,41,57,33,44,14,67,222,224,16,16,26,57,118,153,49,36,60,131,172,62,163,216,200,21,192,240,49,215,76,98,139,16,75,200,12,83,10,152,124,38,8,147,207,4,49,67,204,30,147,220,228,17,160,48,144,204,31,133,108,193,248,48,81,140,39,1,133,137,96,252,153,137,102,161,101,104,9,90,65,102,142,0,21,227,67,99,110,24,70,186,6,143,0,198,135,82,45,152,157,65,166,147,161,100,248,8,192,252,209,26,20,106,13,161,0,228,10,229,126,129,128,150,92,173,60,19,20,16,32,103,255,41,13,10,237,228,134,48,56,4,168,72,12,34,186,194,19,71,64,101,144,152,31,42,131,220,254,80,32,128,74,190,27,157,32,114,165,90,49,48,128,13,34,249,110,116,130,200,149,106,197,0,3,208,16,218,24,254,146,19,130,82,33,216,64,162,9,137,102,128,164,84,146,82,161,210,32,20,12,204,32,241,1,163,20,236,4,52,71,168,97,36,48,131,196,7,140,82,176,19,24,128,6,208,249,35,167,48,56,12,27,241,13,36,192,0,212,53,228,237,39,233,118,67,62,160,146,239,142,17,147,68,73,173,17,10,208,26,31,10,82,5,149,96,8,6,137,81,34,154,83,11,6,200,6,164,10,42,138,1,3,232,248,21,144,42,168,85,138,1,26,4,135,134,116,131,0,221,33,38,29,28,26,210,13,2,106,129,68,171,52,88,204,101,11,81,65,0,173,1,35,87,42,84,138,161,0,3,84,51,25,141,103,54,160,94,128,1,110,128,26,224,146,209,120,102,3,234,5,48,130,133,71,140,209,160,24,98,252,9,24,192,70,48,35,198,104,80,12,49,254,4,72,52,91,6,140,82,173,24,64,115,128,25,38,250,19,194,2,51,128,5,48,192,13,84,3,93,162,48,82,140,36,51,201,68,82,14,96,255,105,182,146,67,65,165,16,64,133,70,59,26,78,5,160,49,228,204,23,131,196,160,80,17,0,198,135,28,137,0,204,31,45,217,150,249,163,21,32,27,144,104,182,228,106,13,162,208,202,149,202,1,10,125,70,34,19,201,196,177,16,4,8,33,28,77,142,6,197,0,18,25,72,100,2,72,100,76,16,173,92,41,24,160,51,132,53,91,3,70,41,216,9,0,82,1,16,154,254,166,164,233,111,75,218,186,166,42,83,215,244,55,5,41,12,10,233,240,254,85,72,20,164,2,236,75,139,146,125,105,66,26,151,38,165,73,104,17,122,231,72,100,18,129,212,248,147,105,14,30,1,178,2,9,153,132,33,99,7,211,154,255,230,149,137,111,158,216,252,246,137,68,65,74,133,84,165,54,20,180,227,19,88,64,65,106,1,202,22,70,158,254,84,176,249,247,72,100,18,153,68,33,85,192,224,51,151,140,20,169,193,97,172,152,255,18,19,73,34,67,34,35,145,73,100,36,50,236,5,35,223,100,52,127,77,81,91,215,84,51,21,204,69,19,31,137,128,84,97,164,152,73,38,162,133,168,44,81,27,37,218,131,217,252,95,24,73,102,226,137,32,160,144,42,36,10,169,193,100,76,217,34,134,146,121,136,132,76,34,147,104,15,73,35,210,134,199,206,177,87,12,84,187,220,238,51,144,236,21,75,194,94,183,8,1};
static u32 take(u32 *pos, int n) {
    u32 v = 0;
    for (int i = 0; i < n; i++, (*pos)++)
        v |= ((font_bits[*pos >> 3] >> (*pos & 7)) & 1u) << i;
    return v;
}
__attribute__((noinline)) static void glyph(int id, u16 *rows) {
    u32 pos = font_at[id >> 3];
    for (int k = id & 7; k >= 0; k--) {
        u32 p = 0;
        for (int y = 0; y < 12; y++) {
            if (take(&pos, 1)) p = take(&pos, 1) ? take(&pos, 12) : font_top[take(&pos, 5)];
            rows[y] = p;
        }
    }
}
static const u8 ascii_end = 25;
static const u8 str[] = {69,75,41,0,67,64,39,65,81,54,0,79,76,40,81,50,0,44,55,63,0,67,64,39,57,40,50,81,0,42,78,80,0,67,64,39,69,75,41,0,76,40,81,50,0,43,61,65,41,0,59,80,43,81,47,80,45,0,73,55,49,81,0,79,75,41,0,67,64,39,76,40,81,50,0,43,61,65,47,0,61,47,61,47,0,57,40,50,81,0,65,81,54,0,43,71,48,75,80,0,57,39,57,39,81,47,80,45,0,43,80,45,56,77,48,0,44,55,63,15,25,1,0,33,31,44,55,63,0,66,38,80,43,81,47,80,45,0,78,52,55,53,0,42,81,58,3,0,42,81,58,4,0,42,81,58,5,0,42,81,58,6,0,42,81,58,7,0,42,81,58,8,0,62,40,44,3,0,62,40,44,4,0,62,40,44,5,0,62,40,44,6,0,62,40,44,7,0,62,40,44,8,0,54,81,58,95,0,97,28,92,95,0,96,94,95,0,12,20,21,98,89,0,40,80,44,30,26,0,90,35,32,68,81,51,0,65,42,65,42,0,50,72,46,70,30,26,0,62,58,76,42,81,0,88,93,0,60,81,70,53,45,0,83,53,40,70,96,94,0,47,40,80,32,87,0,83,86,43,71,74,0,83,86,69,49,80,0,12,20,21,91,85,0,43,71,74,0,69,49,80,0,27,32,34,34,0,82,84,0,36,29,37,0,23,17,16,22,255,17,19,13,255,17,14,18,21,24,0,3,0,4,0,5,0,6,0,7,0,8,0,9,0,10,0,11,0,3,2,0,3,3,0};
static const u16 chara_s[] = {0,4,11,17,21,29,33,40,45,50,58,63,67,75,80,85,90,94,100,109,116,123,129,138};
static const u16 mach_s[] = {143,148,153,158,163,168,173,178,183,188,193,198};
static const u16 cat_s[] = {203,208,213,217};
static const u16 item_s[] = {223,229,236,241,248,254,257,263,270};
static const u16 cpu_s[] = {276,282,288,294,298};
static const u16 num_s[] = {329,331,333,335,337,339,341,343,345,347,350};
#define S_KEEP 302
#define S_MIXED 307
#define S_BACK 310
#define S_FOOT 314

#define BG     0x1C8080
#define LINE   0x608080
#define WHITE  0xEB8080

__attribute__((noinline)) static void pixel(volatile u16 *fb, int x, int y, u32 c) {
    fb[y * 608 + x] = (u16)(((c >> 8) & 0xFF00) | ((x & 1) ? (c & 0xFF) : ((c >> 8) & 0xFF)));
}
__attribute__((noinline)) static void rect(volatile u16 *fb, int x0, int y0, int w, int h, u32 c) {
    /* x0 と w は偶数。2ドットまとめて書く */
    u32 y8 = c >> 16, uu = (c >> 8) & 0xFF, vv = c & 0xFF;
    u32 two = (y8 << 24) | (uu << 16) | (y8 << 8) | vv;
    for (int y = y0; y < y0 + h; y++)
        for (int x = x0; x < x0 + w; x += 2)
            *(volatile u32 *)&fb[y * 608 + x] = two;
}
static const u8 corner[4] = {6, 4, 2, 2};
static int inset(int j, int h) {                /* 角の丸み */
    int d = j < h - 1 - j ? j : h - 1 - j;
    return d < 4 ? corner[d] : 0;
}
__attribute__((noinline)) static void pill(volatile u16 *fb, int x, int y, int w, int h, u32 c) {
    for (int j = 0; j < h; j++) {
        int i = inset(j, h);
        rect(fb, x + i, y + j, w - 2 * i, 1, c);
    }
}
__attribute__((noinline)) static void textn(volatile u16 *fb, int at, int x0, int y0, int max) {
    for (const u8 *s = str + at; *s && max--; s++) {
        if (*s == 255) { x0 += 8; continue; }
        u16 rows[12];
        glyph(*s - 1, rows);
        for (int y = 0; y < 16; y++)
            for (int x = 0; x < 16; x++) {
                int n = 0;
                for (int k = 0; k < 4; k++)
                    n += (rows[(y * 3 + (k & 2)) >> 2] >> ((x * 3 + (k & 1) * 2) >> 2)) & 1;
                if (!n) continue;
                volatile u16 *p = &fb[(y0 + y) * 608 + x0 + x];
                if (n == 4) *p = 0xEB80;
                else {                          /* ふちはなめらかに混ぜる */
                    int bg = *p >> 8;
                    *(volatile u8 *)p = bg + (((235 - bg) * n) >> 2);
                }
            }
        x0 += *s <= ascii_end ? 8 : 16;
    }
}

static void text(volatile u16 *fb, int at, int x0, int y0) {
    textn(fb, at, x0, y0, 99);
}

#define ACCENT 0x77C382
#define SELECT 0x3CA481
#define OFFCOL 0x508080
#define TITLE  0x1E8880

/* 背景を暗くして透けさせる */
__attribute__((noinline)) static void shade(volatile u16 *fb, int x0, int y0, int w, int h) {
    for (int y = y0; y < y0 + h; y++)
        for (int x = x0 + inset(y - y0, h); x < x0 + w - inset(y - y0, h); x += 2) {
            volatile u32 *p = (volatile u32 *)&fb[y * 608 + x];
            *p = ((*p >> 1) & 0x7F7F7F7F) + 0x00400040;
        }
}

__attribute__((noinline)) static void cpu_page(volatile u16 *fb, int top, u32 sub) {
    text(fb, cpu_s[2], 48, top);
    text(fb, cpu_s[3], 168, top);
    text(fb, cpu_s[4], 320, top);
    for (int row = 0; row < 12; row++) {
        int y = top + (row + 1) * 20;
        if ((u32)row == sub - 1) {
            pill(fb, 44, y, 424, 20, SELECT);
            pill(fb, COL ? 312 : 160, y + 1, 144, 18, ACCENT);
        }
        if (row) text(fb, num_s[row - 1], 64, y + 2);
        else textn(fb, cpu_s[0], 48, y + 2, 2);                  /* 全員 */
        for (int col = 0; col < 2; col++) {
            volatile u8 *tbl = col ? VEH : CHR;
            u8 v = tbl[row ? row : 1];
            int mixed = 0;
            if (!row)
                for (int k = 2; k < 12; k++) if (tbl[k] != v) mixed = 1;
            text(fb, mixed ? S_MIXED : !v ? S_KEEP : col ? mach_s[v - 1] : chara_s[v - 1],
                 col ? 320 : 168, y + 2);
        }
    }
}

void draw(u32 dest) {
    if (!OPEN) return;
    volatile u16 *fb = (volatile u16 *)dest;
    u32 cat = CAT, sub = SUB;
    int h = cat == CPUCAT ? 13 * 20 : sizes[cat] * 22;

    shade(fb, 40, 70, 432, h + 62);
    pill(fb, 40, 66, 432, 30, TITLE);                            /* タイトル */
    rect(fb, 56, 92, 400, 2, ACCENT);
    text(fb, S_FOOT, 56, 72);
    for (u32 i = 0; i < CATS; i++) {                             /* タブ */
        int x = 40 + i * 108;
        if (i == cat) pill(fb, x + 6, 97, 96, 22, sub ? SELECT : ACCENT);
        text(fb, cat_s[i], x + 18, 100);
    }

    if (cat == CPUCAT) {
        cpu_page(fb, 124, sub);
    } else {
        for (int i = 0; i < sizes[cat]; i++) {
            int y = 124 + i * 22;
            u32 item = items[cat][i];
            int on = (ON >> item) & 1;
            if ((u32)i == sub - 1) {
                pill(fb, 46, y, 420, 22, SELECT);
                rect(fb, 52, y + 4, 4, 14, ACCENT);
            }
            text(fb, item_s[item], 64, y + 3);
            pill(fb, 418, y + 4, 36, 14, on ? ACCENT : OFFCOL);  /* スイッチ */
            pill(fb, on ? 440 : 420, y + 5, 12, 12, WHITE);
        }
    }

    for (int y = 62; y < 420; y++)
        for (int x = 32; x < 480; x += 16)
            __asm__ volatile("dcbf 0,%0" :: "r"(&fb[y * 608 + x]) : "memory");
}
