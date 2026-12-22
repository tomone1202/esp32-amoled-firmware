/**
 * 480x480 像素風錶面 v3（模擬器預覽）
 *   對戰畫面風格：上方野生怪獸＋日期與電量條，下方自己的怪獸＋時間與經驗條，底部對話框。
 *   整張畫在 120x120 的邏輯畫布上，放大 4 倍顯示，像素才會方正。
 *   上下滑：換樣式（其他款在 watch_styles.c），畫面跟著手指走。
 *   點畫面：對話框換下一句；「攻擊」那句會讓上方怪獸閃爍。
 *   v8：UI 改版（天空漸層、資訊面板、分段狀態條）；超夢官方繪圖、夢幻（使用者指定圖）。
 *   第 1 頁：App 桌面替身，用來預覽「右滑出錶面」的手感。
 */
#include <string.h>
#include "game.h"
#include "pix.h"
#include "watch_face.h"
#include "watch_styles.h"
#include <time.h>
#ifdef ESP_PLATFORM
#include "esp_log.h"
#include "nvs.h"
#endif
#include "lvgl/lvgl.h"

#define LW 120
#define LH 120
#define PX 4

/* ---------- 色盤 ---------- */
#define C_BG      0xE6E6F5
#define C_INK     0x283040
#define C_WHITE   0xF8F8FF
#define C_HP      0x38C048
#define C_XP      0x48A0F8
#define C_BAR_BG  0x485060
#define C_GRASS   0x78C860
#define C_GRASS_L 0xA8E088

static pix_view_t g_views[2];        /* 目前這款，和滑動時的隔壁那款 */
static pix_view_t * g_view = &g_views[0];   /* 正在畫的那張 */
static lv_obj_t * g_canvas[2];
static int g_cur, g_style;
static bool g_face_active = true;
static int g_battery = 72;   /* 模擬器假電量；板子由 watch_face_set_battery 給 */
static int g_tick;
static int g_msg;
static int g_flash;

/* ---------- 畫素 ---------- */
static inline void px(int x, int y, uint32_t rgb)
{
    if(x < 0 || y < 0 || x >= LW || y >= LH) return;
    uint16_t * row = (uint16_t *)(g_view->small.data + (uint32_t)y * g_view->small.header.stride);
    row[x] = lv_color_to_u16(lv_color_hex(rgb));
}

static void fill(int x, int y, int w, int h, uint32_t rgb)
{
    for(int j = 0; j < h; j++)
        for(int i = 0; i < w; i++) px(x + i, y + j, rgb);
}

static void hline(int x0, int x1, int y, uint32_t rgb) { for(int x = x0; x <= x1; x++) px(x, y, rgb); }
static void vline(int x, int y0, int y1, uint32_t rgb) { for(int y = y0; y <= y1; y++) px(x, y, rgb); }

static void rect(int x0, int y0, int x1, int y1, uint32_t rgb)
{
    hline(x0, x1, y0, rgb); hline(x0, x1, y1, rgb);
    vline(x0, y0, y1, rgb); vline(x1, y0, y1, rgb);
}

static void ellipse(int cx, int cy, int rx, int ry)
{
    for(int y = -ry; y <= ry; y++)
        for(int x = -rx; x <= rx; x++)
            if(x * x * ry * ry + y * y * rx * rx <= rx * rx * ry * ry)
                px(cx + x, cy + y, y < 0 ? C_GRASS_L : C_GRASS);
}

/* ---------- 3x5 像素字型（每列 3 bit，左邊是高位） ---------- */
#define G(a, b, c, d, e) (uint16_t)(((a) << 12) | ((b) << 9) | ((c) << 6) | ((d) << 3) | (e))

static uint16_t glyph(char c)
{
    switch(c) {
        case '0': return G(07, 05, 05, 05, 07);
        case '1': return G(02, 06, 02, 02, 07);
        case '2': return G(07, 01, 07, 04, 07);
        case '3': return G(07, 01, 07, 01, 07);
        case '4': return G(05, 05, 07, 01, 01);
        case '5': return G(07, 04, 07, 01, 07);
        case '6': return G(07, 04, 07, 05, 07);
        case '7': return G(07, 01, 01, 01, 01);
        case '8': return G(07, 05, 07, 05, 07);
        case '9': return G(07, 05, 07, 01, 07);
        case 'A': return G(02, 05, 07, 05, 05);
        case 'B': return G(06, 05, 06, 05, 06);
        case 'C': return G(03, 04, 04, 04, 03);
        case 'D': return G(06, 05, 05, 05, 06);
        case 'E': return G(07, 04, 06, 04, 07);
        case 'F': return G(07, 04, 06, 04, 04);
        case 'G': return G(03, 04, 05, 05, 03);
        case 'H': return G(05, 05, 07, 05, 05);
        case 'I': return G(07, 02, 02, 02, 07);
        case 'J': return G(01, 01, 01, 05, 02);
        case 'K': return G(05, 05, 06, 05, 05);
        case 'L': return G(04, 04, 04, 04, 07);
        case 'M': return G(05, 07, 07, 05, 05);
        case 'N': return G(06, 05, 05, 05, 05);
        case 'O': return G(02, 05, 05, 05, 02);
        case 'P': return G(06, 05, 06, 04, 04);
        case 'Q': return G(02, 05, 05, 06, 03);
        case 'R': return G(06, 05, 06, 05, 05);
        case 'S': return G(03, 04, 02, 01, 06);
        case 'T': return G(07, 02, 02, 02, 02);
        case 'U': return G(05, 05, 05, 05, 07);
        case 'V': return G(05, 05, 05, 05, 02);
        case 'W': return G(05, 05, 05, 07, 05);
        case 'X': return G(05, 05, 02, 05, 05);
        case 'Y': return G(05, 05, 02, 02, 02);
        case 'Z': return G(07, 01, 02, 04, 07);
        case '.': return G(00, 00, 00, 00, 02);
        case ':': return G(00, 02, 00, 02, 00);
        case '!': return G(02, 02, 02, 00, 02);
        case '\'': return G(02, 02, 00, 00, 00);
        case '-': return G(00, 00, 07, 00, 00);
        case '>': return G(04, 06, 07, 06, 04);
        default:  return 0;
    }
}

static void text(int x, int y, const char * s, int scale, uint32_t rgb)
{
    for(; *s; s++, x += 4 * scale) {
        uint16_t g = glyph(*s);
        for(int r = 0; r < 5; r++)
            for(int c = 0; c < 3; c++)
                if(g & (1u << ((4 - r) * 3 + (2 - c))))
                    fill(x + c * scale, y + r * scale, scale, scale, rgb);
    }
}


/* ---------- 超夢 vs 皮卡丘（遊戲 sprite 轉換） ---------- */
static const char * const MEWTWO[58] = {
"....................................ab..............",
    "...................................acdb.............",
    "...................................addb.............",
    ".......................ab......aaaadddb.............",
    "......................acca..aaeccdddadb.............",
    ".....................accccfacccccccddab.............",
    "......................bddddddacccccdddcb............",
    ".......................bddddddedccddddceb...........",
    "............gggg.......bddddddddddddddccf...........",
    ".........ghhiiiihh......bdddddddddddddecf...........",
    ".......ghiiiiihhhhh......addddddeeddddecb...........",
    ".....ghiiihhfg..ghhg.....bdddddccceddddhd...........",
    "....giiiihgf.....fhhg.....dddabdcccadddgb...........",
    "...hiiiigf........fhg.....ddddbabccddddeb...........",
    "..hjiiihf.........ghhg....ddddfjfbcacdddb...........",
    ".hjjjihg...........ghg...bbdddgfhcbaccdddf..........",
    ".gjjjihf...........ghg...abcdddddddcccaddf..........",
    "fiiiihf.........addfhhf.bdebffbeddeddffb............",
    "fhiiig..........dccdfhf.bdef...beebbf...............",
    "fhhhhf..........dccdfhf..aebbbbaeeb..aab............",
    ".fhhh...........bddffhg..bbddddaaeebbcccb...........",
    "..fff...........ffbeff..ffdaabdddaeedccdb...........",
    "................ifeeef.bddacccedddeedccda...........",
    "...............affeeeebccdfccebdddddddddf...........",
    "..............adfeeeeebccdfdebadddddedddf...........",
    ".............bdcdaeeeeebdeeabbebddddaeef............",
    ".............bdcdaeeeeeebbf...bebeeeaaaf............",
    "..............bdfeeefbeebf.....bdbffeeef............",
    ".............gifffbfeebff......beddddeefb...........",
    ".............hiiihhg............bddddddefeb.........",
    "............hiiiihhg...........beddddehgefebf.......",
    "............giiiiihhg........bbbadddeijjbfbeebf.....",
    "............giiiiihhg......baccddaddhjjjjbbeeeebf...",
    "............giiiiiihhg....bcccccddadgjjjjjgbeeeeef..",
    "............giiiiiiihhgg..cccccccdaegjjjjjgebeebeef.",
    "............ghiiiiiiiihhgbcccccccddaiijjjiigebebeeef",
    "............hhiiiiiiiiiiiacccccccddbiiiiiiigebedbeef",
    ".............ghiiiiiiiiibacccccccddbiiiiiiigeefdbfdb",
    ".............fhhiiiiiiiibcccccccdddbiiiiiiigeeffeef.",
    ".............fhhiiiiiiiibccccccdddahiiiiiigeeef.ff..",
    "..............ghhhiiiiiibdccccddddbiiiiiiigeeef.....",
    "...............fhhhhhhhhbddddddddfhhiiiihgeeef......",
    "................hhhhhhhhhaddddddfhhhhiihgeeef.......",
    "................fhhhhhhhhbdddddfhhhhhhhgeeef........",
    ".................fghhhhhhhdddefhhhhhhhfeeeb.........",
    "...................fghhhhheeefhhhhhhffeeeb..........",
    ".....................ffghheeefhhhhff.feeef..........",
    "........................fbeeffffff..feeeeeb.........",
    ".........................beef.......eeeeeeb.........",
    "........................bddef.......aaeeeeeb........",
    "........................adddfb.....feeaeeeeebb......",
    ".......................bddddbef....feeaeeeddddaf....",
    "......................baddddbef........ffddccbdcf...",
    "....................bbdddaddeb...........fdccfedf...",
    "...................bccddbdcdef...........feeefff....",
    "...................bccddbdcdb.............fff.......",
    "...................bddebbeeef.......................",
    "....................ffff.fff........................",
};

/* 自己的怪獸（夢幻，第五世代遊戲背面 sprite） */
static const char * const PIKACHU[43] = {
"......................................kk....",
    "......................................kk....",
    ".....................................kkk....",
    "....................................klkk....",
    "...................................klkkk....",
    "..................................kmlkkl....",
    "......kkkkl......................kmmnkk.....",
    "......klklkkkl...................kmmnkk.....",
    ".......klklkkkkkl...............kmmnnnk.....",
    ".......kkkkkkknmmkl.............kmmnnnl.....",
    "........kkkkkknnmmmkk..........kmmnnnn......",
    "..........kkklnnnnmmmkk........kmmnnnn......",
    "...........kklnnnnnnmmmk......kmmnnnnk......",
    ".............knnnnnnnnmmkk....kmmnnnnk......",
    "..............kknnnnnnnnnllkkkmmnnnnnk......",
    "................knnlnnmmmmmmnkmnnnnnk.......",
    "......lkkk.......knmnmmmmmmmnnnnnnnk........",
    "...lkkmmmk.......nmnmmmmmmmnnnnnnnnk........",
    "lkkmmmmnnnk.....kmnmnmmmmnnnnnnnnnnnk.......",
    "kmmmmnnnnnk.....knmnmnmnnnnnnnnnnnnnk.......",
    "kmmnnnnnnnk....kmmnmnmnnnnnnnnnnnnnkmk......",
    ".kmnnnnnnnnk...knnmnmnnnnnnnnnnnnnnkkk......",
    ".kmnnnnnnnnk..knmmnmnnnnnnnnnnnnnnnkkk......",
    ".kmmnnnnnnnk..knnnmnnnnnnnnnnnnnnnnnkn......",
    "..kmnnnnnnnk..knnnnnnnnnnnnnnnnnnnllnnl.....",
    "..kmnnnnnnnnkknnnnnnnnnnnnnnnnnnnllllnk.....",
    "..kmmnnnnnnnkknnnnnnnnnnnnnnnnnnnllllnk.....",
    "...kmnnnnnnnknnnnkknnnnnnnnnnnnnnnllnn......",
    "...kmmnnnnnnknnkkmknnnnnnnnnnnnnnnnnnn......",
    "....kmnnnnnnklkmmnklllllllnnnnnnnnnnnk......",
    "....kmnnnnnnkmnnnnklllllllllnnnnnnnnk.......",
    "....kmnnnnnnnnnnnnklllllllllllnnnnnnnk......",
    ".....knnnnnnnnkknnkllllllllllnnnnnnnnnl..l..",
    ".....knnnnnnnklknklllllllnnnnnnnnnnnnnnkknk.",
    "......nnnnnnknnknknnnnnnnnnnnnnnnnnnnnnnnnnk",
    "......nnnnkknnkmnknnnnnnnnnnnnnnnnnnnnnnnnk.",
    "......nnkkknmnkmnkkknnnnnnnnnnnnnnnnnnnnnnnk",
    "......kk..kmllknnllkllllllnnnnnnnnnnnknnnkk.",
    "..........kllkllkllklllllllllnnnnnnnnk......",
    "...........klkkkllklllllllllnnnnnnnnnk......",
    "...........knnllllkllllllnnnnnnnnnnnnk......",
    "...........knnnnklknnnnnnnnnnnnnnnnnk.......",
    "............knnnkllnnnnnnnnnnnnnnnnnk.......",
};

static const char * const DROP[5] = { "..k..", ".kbk.", "kbbbk", "kbcbk", ".kkk." };
static const char * const STAR[5] = { "..p..", "ppppp", ".ppp.", ".p.p.", "p...p" };

static uint32_t pal(char c)
{
    switch(c) {
        case 'k': return C_INK;
        case 'g': return 0x58C858;
        case 'G': return 0x2E8B57;
        case 'l': return 0x98E070;
        case 'w': return 0xFFFFFF;
        case 'p': return 0xF08098;
        case 'b': return 0x5878F0;
        case 'B': return 0x3048B0;
        case 'c': return 0x98B8FF;
        case 'o': return 0xF09030;
        default:  return 0xFFFFFFFF;
    }
}

static void sprite(int x, int y, const char * const * rows, int n)
{
    for(int r = 0; r < n; r++) {
        int w = (int)strlen(rows[r]);
        for(int c = 0; c < w; c++) {
            uint32_t rgb = pal(rows[r][c]);
            if(rgb != 0xFFFFFFFF) px(x + c, y + r, rgb);
        }
    }
}

static uint32_t pal_v3(char c)
{
    switch(c) {
        case 'a': return 0x8888B0;
        case 'b': return 0x505068;
        case 'c': return 0xF8F8F8;
        case 'd': return 0xE0E0F0;
        case 'e': return 0xB8B8D0;
        case 'f': return 0x101010;
        case 'g': return 0x703090;
        case 'h': return 0x8858A8;
        case 'i': return 0xB080D0;
        case 'j': return 0xE0B0F8;
        case 'k': return 0x030303;
        case 'l': return 0xD73707;
        case 'm': return 0xFFFFFF;
        case 'n': return 0xEFD72F;
        default:  return 0xFFFFFFFF;
    }
}

static void sprite_v3(int x, int y, const char * const * rows, int n)
{
    for(int r = 0; r < n; r++) {
        int w = (int)strlen(rows[r]);
        for(int c = 0; c < w; c++) {
            uint32_t rgb = pal_v3(rows[r][c]);
            if(rgb != 0xFFFFFFFF) px(x + c, y + r, rgb);
        }
    }
}

static void bar(int x, int y, int w, int pct, uint32_t rgb)
{
    rect(x, y, x + w - 1, y + 4, C_INK);
    fill(x + 1, y + 1, w - 2, 3, C_BAR_BG);
    int filled = (w - 2) * pct / 100;
    if(filled > 0) fill(x + 1, y + 1, filled, 3, rgb);
}

/* 資訊面板：白底、雙框、右下陰影 */
static void panel(int x, int y, int w, int h)
{
    fill(x + 2, y + 2, w, h, 0x8E9AAF);
    fill(x, y, w, h, C_WHITE);
    rect(x, y, x + w - 1, y + h - 1, C_INK);
    rect(x + 2, y + 2, x + w - 3, y + h - 3, 0xD8DCE6);
}

/* 分段式狀態條（每 5px 留 1px 空隙） */
static void hbar(int x, int y, int w, int pct, uint32_t rgb)
{
    rect(x, y, x + w - 1, y + 4, C_INK);
    fill(x + 1, y + 1, w - 2, 3, C_BAR_BG);
    int fw = (w - 2) * pct / 100;
    for(int i = 0; i < fw; i++) {
        if(i % 5 == 4) continue;
        fill(x + 1 + i, y + 1, 1, 3, rgb);
    }
}

/* ---------- 對話 ---------- */
typedef struct { const char * l1; const char * l2; bool attack; } msg_t;
static const msg_t MSGS[] = {
    { "一起出發吧!", "",          false },
    { "野生的超夢",   "出現了!",   false },
    { "皮卡丘使用",   "撞擊!",     true  },
    { "效果絕佳!",    "",          false },
};
#define MSG_COUNT (int)(sizeof(MSGS) / sizeof(MSGS[0]))

/* ---------- 一整格畫面 ---------- */
static void draw_battle(void)
{
    time_t now = time(NULL);
    struct tm * t = localtime(&now);
    static const char * const WD[] = { "週日", "週一", "週二", "週三", "週四", "週五", "週六" };
    char buf[16];

    /* 場景：天空三段漸層＋草地 */
    fill(0, 0, LW, 26, 0xAFD7F2);
    fill(0, 26, LW, 20, 0xC9E6F8);
    fill(0, 46, LW, 14, 0xE2F2FC);
    fill(0, 60, LW, 20, 0xA9D68F);
    fill(0, 80, LW, 12, 0x9CCB7E);
    fill(0, 92, LW, LH - 92, 0x000000);   /* 對話框外圍也要塗，不然會留著上一款的殘影 */

    int bob = (g_tick / 2) % 2;

    /* 上方：野生怪獸（超夢） */
    ellipse(94, 57, 21, 4);
    bool hide_enemy = g_flash > 0 && (g_flash % 2);
    if(!hide_enemy) sprite_v3(68, 1 - bob, MEWTWO, 58);

    /* 上方資訊面板：名字／等級／電量 */
    panel(2, 2, 64, 24);
    pix_textz(5, 4, "超夢", C_INK);
    text(34, 7, "LV50", 1, C_INK);
    pix_textz(5, 14, "電量", 0xB87A1E);
    hbar(32, 16, 30, g_battery, C_HP);

    /* 日期（大字）＋年份 */
    if(t) {
        lv_snprintf(buf, sizeof(buf), "%02d.%02d", t->tm_mon + 1, t->tm_mday);
        text(4, 29, buf, 2, C_INK);
        lv_snprintf(buf, sizeof(buf), "%04d", t->tm_year + 1900);
        text(46, 33, buf, 1, C_INK);
    }

    /* 下方：自己的怪獸（皮卡丘，背影） */
    ellipse(28, 88, 22, 5);
    sprite_v3(6, 46 - (1 - bob), PIKACHU, 43);

    /* 時間（大字）＋星期 */
    int day_pct = 0;
    if(t) {
        pix_textz(44, 57, WD[t->tm_wday], C_INK);
        lv_snprintf(buf, sizeof(buf), "%02d:%02d", t->tm_hour, t->tm_min);
        text(70, 60, buf, 2, C_INK);
        day_pct = (t->tm_hour * 60 + t->tm_min) * 100 / (24 * 60);
    }

    /* 下方資訊面板：名字／等級／經驗（＝今天過了多少） */
    panel(48, 70, 70, 22);
    pix_textz(51, 72, "皮卡丘", C_INK);
    text(92, 75, "LV12", 1, C_INK);
    pix_textz(51, 82, "經驗", 0x3D7BD6);
    hbar(76, 85, 38, day_pct, C_XP);

    /* 對話框（雙框線） */
    fill(3, 92, 114, 25, C_WHITE);
    rect(3, 92, 116, 116, C_INK);
    rect(5, 94, 114, 114, C_INK);
    const msg_t * m = &MSGS[g_msg];
    if(bob) text(9, 98, ">", 1, C_INK);
    pix_textz(15, 96, m->l1, C_INK);
    pix_textz(15, 105, m->l2, C_INK);
    sprite(100, 100, DROP, 5);
    sprite(108, 100, STAR, 5);
}

/* ---------- 記住選的樣式（模擬器不存） ---------- */
#ifdef ESP_PLATFORM
static int style_load(void)
{
    nvs_handle_t h;
    uint8_t style = 0;
    if(nvs_open("watchface", NVS_READONLY, &h) == ESP_OK) {
        if(nvs_get_u8(h, "style", &style) != ESP_OK) style = 0;
        nvs_close(h);
    }
    return style < WATCH_STYLE_COUNT ? style : 0;
}

static void style_save(void)
{
    nvs_handle_t h;
    esp_err_t err = nvs_open("watchface", NVS_READWRITE, &h);
    if(err == ESP_OK) {
        err = nvs_set_u8(h, "style", (uint8_t)g_style);
        if(err == ESP_OK) err = nvs_commit(h);
        nvs_close(h);
    }
    if(err != ESP_OK) ESP_LOGW("watch", "save style failed: %s", esp_err_to_name(err));
}
#else
static int style_load(void) { return 0; }
static void style_save(void) { }
#endif

static void draw_slot(int slot, int style)
{
    g_view = &g_views[slot];
    pix_begin(g_view);
    if(style == 0) {
        draw_battle();
    }
    else {
        const time_t now = time(NULL);
        const struct tm * t = localtime(&now);
        if(t) watch_style_draw(style, t, g_battery, g_tick);
    }
    pix_present(g_canvas[slot], g_view);
}

static void draw_frame(void) { draw_slot(g_cur, g_style); }

/* ---------- 上下滑換樣式：兩張畫布，畫面跟著手指走，放開後滑到定位 ---------- */
#define DRAG_START 12       /* 移動超過這個距離才算滑動，不然是點擊 */
#define DRAG_COMMIT 90      /* 拖超過這個距離就換 */
#define FLICK_MIN 24        /* 快速輕甩：在 FLICK_MS 內放開，拖這麼短也算 */
#define FLICK_MS 300
#define SLIDE_MS 260

static int g_offset;        /* 目前這張的 y 位移 */
static int g_target;        /* 放開後要滑到哪 */
static int g_side;          /* 隔壁那張：1＝下一款（從下面進來）、-1＝上一款、0＝還沒準備 */
static bool g_dragging, g_drag_blocked, g_ignore_click;
static lv_point_t g_press;
static uint32_t g_press_tick;
static int g_slide_frames;  /* 量順不順用：一次滑動動了幾格 */

static uint32_t g_slide_tick;
static watch_direct_draw_t g_direct;

void watch_face_set_direct_draw(watch_direct_draw_t draw) { g_direct = draw; }

static bool draw_direct(int offset)
{
    return g_direct && g_face_active &&
           g_direct((const uint16_t *)g_views[g_cur].small.data, (const uint16_t *)g_views[!g_cur].small.data, offset, g_side);
}

static int wrap_style(int style) { return (style + WATCH_STYLE_COUNT) % WATCH_STYLE_COUNT; }

static void set_offset(int offset)
{
    const int side = offset < 0 ? 1 : offset > 0 ? -1 : g_side;
    if(side != g_side) {
        if(!g_side && g_direct) lv_refr_now(NULL);   /* 還沒送出的更新先送完，才不會蓋到滑動畫面 */
        g_side = side;
        draw_slot(!g_cur, wrap_style(g_style + side));
    }
    else if(offset == g_offset) return;
    g_offset = offset;
    if(draw_direct(offset)) return;
    if(g_side) lv_obj_remove_flag(g_canvas[!g_cur], LV_OBJ_FLAG_HIDDEN);
    lv_obj_set_y(g_canvas[g_cur], offset);
    if(g_side) lv_obj_set_y(g_canvas[!g_cur], offset + g_side * LH * PX);
}

/* 收尾：滑到底就把隔壁那張變成目前這張 */
static void slide_finish(void)
{
    const bool changed = g_side && LV_ABS(g_offset) >= LH * PX;
    /* 直接送的時候，最後一格已經是定位後的樣子，不用叫 LVGL 再整頁重畫一次 */
    const bool on_screen = g_side && draw_direct(changed ? g_offset : 0);
    lv_display_t * disp = lv_obj_get_display(g_canvas[0]);
    if(on_screen) lv_display_enable_invalidation(disp, false);
    if(changed) {
        g_cur = !g_cur;
        g_style = wrap_style(g_style + g_side);
    }
    g_offset = g_side = 0;
    g_dragging = false;
    lv_obj_set_y(g_canvas[g_cur], 0);
    lv_obj_remove_flag(g_canvas[g_cur], LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_flag(g_canvas[!g_cur], LV_OBJ_FLAG_HIDDEN);
    lv_obj_update_layout(g_canvas[g_cur]);   /* 位置要在停用重畫時就算好 */
    if(on_screen) lv_display_enable_invalidation(disp, true);
    if(changed) style_save();
}

static void slide_exec(void * var, int32_t value) { (void)var; g_slide_frames++; set_offset(value); }
static void slide_done(lv_anim_t * a)
{
    (void)a;
#ifdef ESP_PLATFORM
    ESP_LOGI("watch", "slide: %d frames in %d ms", g_slide_frames, (int)lv_tick_elaps(g_slide_tick));
#endif
    slide_finish();
}

static void slide_to(int target)
{
    lv_anim_t a;
    g_slide_frames = 0;
    g_slide_tick = lv_tick_get();
    g_target = target;
    lv_anim_init(&a);
    lv_anim_set_var(&a, &g_offset);
    lv_anim_set_exec_cb(&a, slide_exec);
    lv_anim_set_values(&a, g_offset, target);
    lv_anim_set_duration(&a, SLIDE_MS);
    lv_anim_set_path_cb(&a, lv_anim_path_ease_out);
    lv_anim_set_completed_cb(&a, slide_done);
    lv_anim_start(&a);
}

static void press_cb(lv_event_t * e)
{
    lv_indev_t * indev = lv_event_get_indev(e);
    /* 上一次還在滑就直接到定位，連續滑才不會卡 */
    if(lv_anim_delete(&g_offset, slide_exec)) {
        g_offset = g_target;
        slide_finish();
    }
    lv_indev_get_point(indev, &g_press);
    g_press_tick = lv_tick_get();
    g_ignore_click = false;
    g_drag_blocked = false;
}

static void pressing_cb(lv_event_t * e)
{
    lv_point_t p;
    lv_indev_get_point(lv_event_get_indev(e), &p);
    const int dx = LV_ABS(p.x - g_press.x);
    int dy = p.y - g_press.y;
    if(g_drag_blocked) return;
    if(!g_dragging) {
        if(dx < DRAG_START && LV_ABS(dy) < DRAG_START) return;
        if(dx >= LV_ABS(dy)) { g_drag_blocked = true; return; }   /* 左右滑交給換頁 */
        g_dragging = g_ignore_click = true;
        /* 扣掉判斷用的那一小段，慢慢拖才不會跳一下；快甩的位移要留著 */
        const int skip = dy < 0 ? -DRAG_START : DRAG_START;
        g_press.y += skip;
        dy -= skip;
    }
    set_offset(LV_CLAMP(-LH * PX, dy, LH * PX));
}

static void release_cb(lv_event_t * e)
{
    if(!g_dragging) return;
    (void)e;
    g_dragging = false;
    const bool flick = lv_tick_elaps(g_press_tick) < FLICK_MS && LV_ABS(g_offset) >= FLICK_MIN;
    const bool commit = LV_ABS(g_offset) >= DRAG_COMMIT || flick;
    slide_to(!commit ? 0 : g_offset < 0 ? -LH * PX : LH * PX);
}

static void tick_cb(lv_timer_t * tm)
{
    (void)tm;
    if(!g_face_active || g_side) return;   /* 滑動中不更新內容，全部時間留給移動 */
    g_tick++;
    if(g_flash > 0) g_flash--;
    draw_frame();
}

static void tap_cb(lv_event_t * e)
{
    (void)e;
    if(g_ignore_click || g_style != 0) return;
    g_msg = (g_msg + 1) % MSG_COUNT;
    if(MSGS[g_msg].attack) g_flash = 6;
    draw_frame();
}

void watch_face_create(lv_obj_t * parent)
{
    if(!pix_view_init(&g_views[0], false) || !pix_view_init(&g_views[1], false)) return;
    g_style = style_load();
    lv_obj_set_style_bg_color(parent, lv_color_hex(C_BG), 0);
    lv_obj_set_style_bg_opa(parent, LV_OPA_COVER, 0);
    lv_obj_remove_flag(parent, LV_OBJ_FLAG_SCROLLABLE);
    for(int i = 0; i < 2; i++) g_canvas[i] = pix_canvas_create(parent, &g_views[i]);
    lv_obj_add_flag(g_canvas[1], LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_event_cb(parent, press_cb, LV_EVENT_PRESSED, NULL);
    lv_obj_add_event_cb(parent, pressing_cb, LV_EVENT_PRESSING, NULL);
    lv_obj_add_event_cb(parent, release_cb, LV_EVENT_RELEASED, NULL);
    lv_obj_add_event_cb(parent, release_cb, LV_EVENT_PRESS_LOST, NULL);
    lv_obj_add_event_cb(parent, tap_cb, LV_EVENT_CLICKED, NULL);
    lv_timer_create(tick_cb, 250, NULL);
    draw_frame();
}

void watch_face_set_active(bool on)
{
    g_face_active = on;
    if(!g_canvas[0]) return;
    if(!on && (g_dragging || g_side)) {   /* 滑到一半被切走：直接收尾 */
        lv_anim_delete(&g_offset, slide_exec);
        slide_finish();
    }
    if(on) draw_frame();
}

void watch_face_set_battery(int pct) { g_battery = pct < 0 ? 0 : (pct > 100 ? 100 : pct); }

#ifndef ESP_PLATFORM   /* 以下只有模擬器用；板子的桌面是 Brookesia */
static lv_obj_t * g_tv;
static lv_obj_t * g_dots[3];

/* ---------- App 桌面替身與頁面指示點 ---------- */
static lv_obj_t * square(lv_obj_t * parent, int w, int h, int radius, uint32_t rgb)
{
    lv_obj_t * o = lv_obj_create(parent);
    lv_obj_remove_style_all(o);
    lv_obj_set_size(o, w, h);
    lv_obj_set_style_radius(o, radius, 0);
    lv_obj_set_style_bg_color(o, lv_color_hex(rgb), 0);
    lv_obj_set_style_bg_opa(o, LV_OPA_COVER, 0);
    lv_obj_remove_flag(o, LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE);
    return o;
}

static void build_apps_page(lv_obj_t * tile)
{
    lv_obj_set_style_bg_color(tile, lv_color_hex(0x10131C), 0);
    lv_obj_set_style_bg_opa(tile, LV_OPA_COVER, 0);
    static const uint32_t colors[12] = {
        0x5B8DEF, 0xEF6B5B, 0x5BC9A0, 0xF2B84B, 0xA06BEF, 0x4BC3F2,
        0xEF5B9C, 0x8BC34A, 0xFF8A4B, 0x6B7BEF, 0x4BD1C2, 0xC38BEF };
    const int cell = 100, gap = 20, cols = 3;
    const int x0 = (480 - (cols * cell + (cols - 1) * gap)) / 2;
    for(int i = 0; i < 12; i++) {
        lv_obj_t * ic = square(tile, cell, cell, 26, colors[i]);
        lv_obj_set_pos(ic, x0 + (i % cols) * (cell + gap), 56 + (i / cols) * (cell + gap - 4));
    }
}

static void tile_changed_cb(lv_event_t * e)
{
    (void)e;
    lv_obj_t * active = lv_tileview_get_tile_active(g_tv);
    int idx = active ? lv_obj_get_x(active) / 480 : 0;   /* 剛建立時 active 是 NULL */
    for(int i = 0; i < 3; i++) {
        lv_obj_set_style_bg_opa(g_dots[i], i == idx ? LV_OPA_COVER : LV_OPA_40, 0);
        lv_obj_set_size(g_dots[i], i == idx ? 22 : 10, 10);
    }
    game_set_active(idx == 2);
}

void app_ui_init(void)
{
    g_tv =lv_tileview_create(lv_screen_active());
    lv_obj_set_scrollbar_mode(g_tv, LV_SCROLLBAR_MODE_OFF);
    lv_obj_t * t0 = lv_tileview_add_tile(g_tv, 0, 0, LV_DIR_RIGHT);
    lv_obj_t * t1 = lv_tileview_add_tile(g_tv, 1, 0, LV_DIR_LEFT | LV_DIR_RIGHT);
    lv_obj_t * t2 = lv_tileview_add_tile(g_tv, 2, 0, LV_DIR_LEFT);

    watch_face_create(t0);
    build_apps_page(t1);
    game_init(t2);

    for(int i = 0; i < 3; i++) {
        g_dots[i] = square(lv_screen_active(), 10, 10, LV_RADIUS_CIRCLE, C_INK);
        lv_obj_align(g_dots[i], LV_ALIGN_BOTTOM_MID, (i - 1) * 28, -2);
    }
    lv_obj_add_event_cb(g_tv, tile_changed_cb, LV_EVENT_SCROLL_END, NULL);
    tile_changed_cb(NULL);
}
#endif   /* !ESP_PLATFORM */
