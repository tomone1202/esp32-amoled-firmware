#include <string.h>
#include "pix.h"
#include "zh_font.h"
#include "hud_font.h"
#ifdef ESP_PLATFORM
#include "esp_heap_caps.h"
#include "esp_log.h"
#else
#include <stdlib.h>
#endif

/* 細字：這一格要用實際解析度畫的字。圖層關係靠 s_stamp：每個小像素記下「被畫的當時已經有幾段文字」，
 * 後來才畫上去的圖（彈出框等）就會蓋住先前的字，跟原本的繪圖順序一致。 */
#define FINE_SCALE 2
#define FINE_MAX 400
typedef struct { const hud_glyph_t * g; int16_t x, y; uint16_t color; uint8_t run; } fine_t;
static pix_view_t * s_view;
static lv_draw_buf_t * s_buf;
static fine_t * s_fine;         /* FINE_MAX 個 */
static uint8_t * s_stamp;       /* PIX_W * PIX_H */
static uint16_t * s_band;       /* 合成一條帶子用：480 x BAND_PX */
static int s_fine_n, s_runs;

static void * big_alloc(size_t size)
{
#ifdef ESP_PLATFORM
    void * mem = heap_caps_aligned_alloc(64, size, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    if(!mem) ESP_LOGE("pix", "no memory for canvas");
#else
    void * mem = malloc(size);
#endif
    if(mem) memset(mem, 0, size);
    return mem;
}

static bool buf_init(lv_draw_buf_t * buf, uint32_t w, uint32_t h)
{
    const uint32_t stride = w * sizeof(uint16_t), size = stride * h;
    void * mem = big_alloc(size);
    if(!mem) return false;
    if(lv_draw_buf_init(buf, w, h, LV_COLOR_FORMAT_RGB565, stride, mem, size) != LV_RESULT_OK) return false;
    lv_draw_buf_set_flag(buf, LV_IMAGE_FLAGS_MODIFIABLE);
    return true;
}

#define BAND_H 8   /* 每 8 列合成一塊重畫區，共 15 塊（LVGL 上限 32） */
#define BIG_W (PIX_W * PIX_SCALE)
#define BAND_PX (BAND_H * PIX_SCALE)

bool pix_view_init(pix_view_t * v, bool fine_text)
{
    v->fine_text = fine_text;
    if(!s_band) s_band = big_alloc(BIG_W * BAND_PX * sizeof(uint16_t));
    if(!s_fine) s_fine = big_alloc(FINE_MAX * sizeof(fine_t));
    if(!s_stamp) s_stamp = big_alloc(PIX_W * PIX_H);
    if(!s_band || !s_fine || !s_stamp) return false;
    return buf_init(&v->small, PIX_W, PIX_H) && buf_init(&v->big, BIG_W, PIX_H * PIX_SCALE);
}

void pix_begin(pix_view_t * v)
{
    s_view = v;
    s_buf = &v->small;
    s_fine_n = s_runs = 0;
    memset(s_stamp, 0, PIX_W * PIX_H);
}

/* 把一條帶子（8 小列＝32 實際列）合成到 s_band：先放大圖，再疊上細字 */
static void compose_band(const pix_view_t * v, int band)
{
    for(int y = 0; y < BAND_H; y++) {
        const uint16_t * src = (const uint16_t *)v->small.data + (band + y) * PIX_W;
        uint16_t * dst = s_band + y * PIX_SCALE * BIG_W;
        for(int x = 0; x < PIX_W; x++)
            for(int k = 0; k < PIX_SCALE; k++) dst[x * PIX_SCALE + k] = src[x];
        for(int k = 1; k < PIX_SCALE; k++) memcpy(dst + k * BIG_W, dst, BIG_W * sizeof(uint16_t));
    }
    const int top = band * PIX_SCALE;
    for(int i = 0; i < s_fine_n; i++) {
        const fine_t * f = &s_fine[i];
        if(f->y >= top + BAND_PX || f->y + HUD_SIZE * FINE_SCALE <= top) continue;
        for(int r = 0; r < HUD_SIZE * FINE_SCALE; r++) {
            int y = f->y + r;
            uint16_t bits = f->g->rows[r / FINE_SCALE];
            if(!bits || y < top || y >= top + BAND_PX) continue;
            const uint8_t * stamp = s_stamp + y / PIX_SCALE * PIX_W;
            for(int c = 0; c < HUD_SIZE * FINE_SCALE; c++) {
                int x = f->x + c;
                if(x < 0 || x >= BIG_W || !(bits >> (HUD_SIZE - 1 - c / FINE_SCALE) & 1)) continue;
                if(stamp[x / PIX_SCALE] < f->run) s_band[(y - top) * BIG_W + x] = f->color;
            }
        }
    }
}

static uint32_t hash_words(uint32_t h, const void * data, size_t bytes)
{
    const uint32_t * p = data;
    for(size_t i = 0; i < bytes / 4; i++) { h = (h ^ p[i]) * 16777619u; h ^= h >> 15; }
    return h;
}
/* 這條帶子的內容指紋：圖、落在這條的字，有字時再加上圖層資訊 */
static uint32_t band_hash(const pix_view_t * v, int band)
{
    const int top = band * PIX_SCALE;
    uint32_t h = hash_words(2166136261u, (const uint16_t *)v->small.data + band * PIX_W, BAND_H * PIX_W * sizeof(uint16_t));
    bool has_text = false;
    for(int i = 0; i < s_fine_n; i++) {
        const fine_t * f = &s_fine[i];
        if(f->y >= top + BAND_PX || f->y + HUD_SIZE * FINE_SCALE <= top) continue;
        uint32_t key[3] = { f->g->cp | (uint32_t)f->color << 16, (uint16_t)f->x | (uint32_t)(uint16_t)f->y << 16, f->run };
        h = hash_words(h, key, sizeof(key));
        has_text = true;
    }
    if(has_text) h = hash_words(h, s_stamp + band * PIX_W, BAND_H * PIX_W);
    return h ? h : 1;   /* 0 留給「還沒畫過」 */
}

void pix_present(lv_obj_t * canvas, pix_view_t * v)
{
    lv_area_t obj;
    lv_obj_get_coords(canvas, &obj);
    for(int band = 0; band < PIX_H; band += BAND_H) {
        /* 合成要搬很多外部記憶體，沒變的帶子整條跳過 */
        uint32_t h = band_hash(v, band);
        if(h == v->band_hash[band / BAND_H]) continue;
        v->band_hash[band / BAND_H] = h;
        compose_band(v, band);
        int x0 = BIG_W, x1 = -1, y0 = 0, y1 = 0;
        for(int r = 0; r < BAND_PX; r++) {
            const uint16_t * src = s_band + r * BIG_W;
            uint16_t * dst = (uint16_t *)v->big.data + (band * PIX_SCALE + r) * BIG_W;
            if(memcmp(src, dst, BIG_W * sizeof(uint16_t)) == 0) continue;   /* 這一列沒變 */
            int a = 0, b = BIG_W - 1;
            while(src[a] == dst[a]) a++;
            while(src[b] == dst[b]) b--;
            memcpy(dst + a, src + a, (b - a + 1) * sizeof(uint16_t));
            if(x1 < 0) y0 = r;
            y1 = r;
            if(a < x0) x0 = a;
            if(b > x1) x1 = b;
        }
        if(x1 < 0) continue;
        lv_area_t area = { obj.x1 + x0, obj.y1 + band * PIX_SCALE + y0, obj.x1 + x1, obj.y1 + band * PIX_SCALE + y1 };
        lv_obj_invalidate_area(canvas, &area);
    }
}

static const hud_glyph_t * hud_glyph(uint32_t cp)
{
    int lo = 0, hi = HUD_GLYPH_N - 1;
    while(lo <= hi) {
        int mid = (lo + hi) / 2;
        if(HUD_GLYPHS[mid].cp == cp) return &HUD_GLYPHS[mid];
        if(HUD_GLYPHS[mid].cp < cp) lo = mid + 1; else hi = mid - 1;
    }
    return NULL;
}
static bool fine_on(void) { return s_view && s_view->fine_text; }
static uint32_t utf8_next(const char ** sp);
/* x、y 是實際像素 */
static void fine_text(int x, int y, const char * s, uint32_t rgb)
{
    if(s_runs < 255) s_runs++;
    uint16_t color = lv_color_to_u16(lv_color_hex(rgb));
    while(*s) {
        const hud_glyph_t * g = hud_glyph(utf8_next(&s));
        if(!g) continue;
        if(s_fine_n < FINE_MAX) s_fine[s_fine_n++] = (fine_t){ g, (int16_t)x, (int16_t)y, color, (uint8_t)s_runs };
        x += g->adv * FINE_SCALE;
    }
}
/* 寬度換算回小像素（無條件進位） */
static int fine_w(const char * s)
{
    int w = 0;
    while(*s) { const hud_glyph_t * g = hud_glyph(utf8_next(&s)); if(g) w += g->adv * FINE_SCALE; }
    return (w + PIX_SCALE - 1) / PIX_SCALE;
}

void pix_px(int x, int y, uint32_t rgb)
{
    if(!s_buf || x < 0 || y < 0 || x >= PIX_W || y >= PIX_H) return;
    uint16_t * row = (uint16_t *)(s_buf->data + (uint32_t)y * s_buf->header.stride);
    row[x] = lv_color_to_u16(lv_color_hex(rgb));
    s_stamp[y * PIX_W + x] = (uint8_t)s_runs;
}

void pix_fill(int x, int y, int w, int h, uint32_t rgb)
{
    for(int j = 0; j < h; j++)
        for(int i = 0; i < w; i++) pix_px(x + i, y + j, rgb);
}

void pix_hline(int x0, int x1, int y, uint32_t rgb) { for(int x = x0; x <= x1; x++) pix_px(x, y, rgb); }
void pix_vline(int x, int y0, int y1, uint32_t rgb) { for(int y = y0; y <= y1; y++) pix_px(x, y, rgb); }

void pix_rect(int x0, int y0, int x1, int y1, uint32_t rgb)
{
    pix_hline(x0, x1, y0, rgb);
    pix_hline(x0, x1, y1, rgb);
    pix_vline(x0, y0, y1, rgb);
    pix_vline(x1, y0, y1, rgb);
}

void pix_ellipse(int cx, int cy, int rx, int ry, uint32_t top, uint32_t bottom)
{
    for(int y = -ry; y <= ry; y++)
        for(int x = -rx; x <= rx; x++)
            if(x * x * ry * ry + y * y * rx * rx <= rx * rx * ry * ry)
                pix_px(cx + x, cy + y, y < 0 ? top : bottom);
}

/* 3x5 像素字型：每列 3 bit，左邊是高位 */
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
        case '+': return G(00, 02, 07, 02, 00);
        case '/': return G(01, 01, 02, 04, 04);
        case '>': return G(04, 06, 07, 06, 04);
        case '?': return G(07, 01, 02, 00, 02);
        case '%': return G(05, 01, 02, 04, 05);
        default:  return 0;
    }
}

void pix_text(int x, int y, const char * s, int scale, uint32_t rgb)
{
    /* 原本的字佔 y..y+4；細字的數字佔第 1~9 列，往上移 2 個實際像素對齊中線。大字（scale 2 以上）維持方塊風 */
    if(scale == 1 && fine_on()) { fine_text(x * PIX_SCALE, y * PIX_SCALE - 2, s, rgb); return; }
    for(; *s; s++, x += 4 * scale) {
        uint16_t g = glyph(*s);
        for(int r = 0; r < 5; r++)
            for(int c = 0; c < 3; c++)
                if(g & (1u << ((4 - r) * 3 + (2 - c))))
                    pix_fill(x + c * scale, y + r * scale, scale, scale, rgb);
    }
}

int pix_text_w(const char * s, int scale)
{
    if(scale == 1 && fine_on()) return fine_w(s);
    int n = (int)strlen(s);
    return n > 0 ? n * 4 * scale - scale : 0;
}

void pix_text_center(int y, const char * s, int scale, uint32_t rgb)
{
    pix_text((PIX_W - pix_text_w(s, scale)) / 2, y, s, scale, rgb);
}

uint32_t pix_pal(char c)
{
    switch(c) {
        case 'k': return 0x283040;   /* 外框 */
        case 'w': return 0xFFFFFF;
        case 'g': return 0x58C858;
        case 'G': return 0x2E8B57;
        case 'l': return 0x98E070;
        case 'p': return 0xF08098;
        case 'b': return 0x4868E0;
        case 'B': return 0x3048B0;
        case 'c': return 0x98B8FF;
        case 'o': return 0xC88040;   /* 木頭 */
        case 'O': return 0x985828;
        case 'y': return 0xF8D030;   /* 金 */
        case 'Y': return 0xC89820;
        case 'r': return 0xE04848;
        case 'f': return 0xF08030;   /* 火焰 */
        case 'h': return 0xC8D0E0;   /* 鋼 */
        case 'H': return 0x6870A0;
        case 's': return 0xF8C8A0;   /* 皮膚 */
        case 'v': return 0x9058C0;   /* 蝙蝠 */
        case 'V': return 0x603890;
        default:  return PIX_NONE;
    }
}

void pix_sprite(int x, int y, const char * const * rows, int n)
{
    for(int r = 0; r < n; r++) {
        int w = (int)strlen(rows[r]);
        for(int c = 0; c < w; c++) {
            uint32_t rgb = pix_pal(rows[r][c]);
            if(rgb != PIX_NONE) pix_px(x + c, y + r, rgb);
        }
    }
}


/* UTF-8 混排文字：ASCII 用 3x5 字型（y+3 對齊），CJK 用 zh_font.h 的 11x11 字型 */
static uint32_t utf8_next(const char ** sp)
{
    const unsigned char * u = (const unsigned char *)*sp;
    uint32_t cp; int n;
    if(u[0] < 0x80) { cp = u[0]; n = 1; }
    else if((u[0] & 0xE0) == 0xC0) { cp = u[0] & 0x1F; n = 2; }
    else if((u[0] & 0xF0) == 0xE0) { cp = u[0] & 0x0F; n = 3; }
    else { cp = u[0] & 0x07; n = 4; }
    /* 只吃真正的續位元組；字串被截斷時不會跨過結尾的 '\0' */
    int i = 1;
    for(; i < n && (u[i] & 0xC0) == 0x80; i++) cp = (cp << 6) | (u[i] & 0x3F);
    *sp += i;
    return cp;
}

void pix_textz(int x, int y, const char * s, uint32_t rgb)
{
    /* 原本的字佔 36 個實際像素高，細字 24，往下移 6 置中 */
    if(fine_on()) { fine_text(x * PIX_SCALE, y * PIX_SCALE + 6, s, rgb); return; }
    while(*s) {
        uint32_t cp = utf8_next(&s);
        if(cp < 0x80) {
            uint16_t g = glyph((char)cp);
            for(int r = 0; r < 5; r++)
                for(int c = 0; c < 3; c++)
                    if(g & (1u << ((4 - r) * 3 + (2 - c)))) pix_px(x + c, y + 2 + r, rgb);
            x += 4;
        }
        else {
            const uint16_t * rows = zh_glyph(cp);
            if(rows) {
                for(int r = 0; r < ZH_H; r++)
                    for(int c = 0; c < ZH_W; c++)
                        if(rows[r] & (1u << (ZH_W - 1 - c))) pix_px(x + c, y + r, rgb);
            }
            x += ZH_ADV;
        }
    }
}

int pix_textz_w(const char * s)
{
    if(fine_on()) return fine_w(s);
    int w = 0;
    while(*s) { uint32_t cp = utf8_next(&s); w += cp < 0x80 ? 4 : ZH_ADV; }
    return w > 0 ? w - 1 : 0;
}

void pix_textz_center(int y, const char * s, uint32_t rgb)
{
    pix_textz((PIX_W - pix_textz_w(s)) / 2, y, s, rgb);
}

lv_obj_t * pix_canvas_create(lv_obj_t * parent, pix_view_t * v)
{
    lv_obj_t * cv = lv_canvas_create(parent);
    lv_canvas_set_draw_buf(cv, &v->big);
    lv_obj_set_pos(cv, 0, 0);
    lv_obj_update_layout(cv);   /* pix_present 要用座標，先算好 */
    lv_obj_remove_flag(cv, LV_OBJ_FLAG_CLICKABLE);
    return cv;
}
