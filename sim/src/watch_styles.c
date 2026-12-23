/* 錶面樣式：1 簡約、2 霓虹落日、3 風景（跟著時間與天氣變）。圖都是原創。
 * 會動的東西集中在少數幾列：pix_present 以 8 列為一條，只重畫有變的條。 */
#include "watch_styles.h"
#include "pix.h"

#define CX 60

static const char * const WEEKDAY[] = { "週日", "週一", "週二", "週三", "週四", "週五", "週六" };

/* ---------- 1 簡約 ---------- */
static void draw_minimal(const struct tm * t)
{
    const uint32_t white = 0xF4F4F4, dim = 0x606468, accent = 0xFF8038;
    char buf[8];
    pix_fill(0, 0, PIX_W, PIX_H, 0x000000);
    lv_snprintf(buf, sizeof(buf), "%02d:%02d", t->tm_hour, t->tm_min);
    pix_text((PIX_W - 95) / 2, 42, buf, 5, white);
    pix_hline(13, 106, 78, 0x24282C);
    pix_hline(13, 13 + 93 * t->tm_sec / 59, 78, accent);   /* 一分鐘走完一條線 */
    pix_textz(13, 86, WEEKDAY[t->tm_wday], dim);
    lv_snprintf(buf, sizeof(buf), "%02d.%02d", t->tm_mon + 1, t->tm_mday);
    pix_text(88, 88, buf, 1, dim);
}

/* ---------- 2 霓虹落日 ---------- */
#define HORIZON 68

static void neon_text(int x, int y, const char * s, int scale, uint32_t glow, uint32_t rgb)
{
    pix_text(x + 1, y + 1, s, scale, glow);
    pix_text(x, y, s, scale, rgb);
}

static void draw_neon(const struct tm * t, int tick)
{
    static const uint32_t SKY[] = { 0x100828, 0x1C0C40, 0x301058, 0x501868, 0x802070 };
    static const uint32_t SUN[] = { 0xFFE868, 0xFFC850, 0xFFA048, 0xFF7058, 0xFF4878, 0xF83098 };
    const uint32_t floor = 0x0C0620, grid = 0xB028C0, cyan = 0x50F0FF;
    char buf[8];

    pix_fill(0, 0, PIX_W, 20, SKY[0]);
    for(int i = 1; i < 5; i++) pix_fill(0, 8 + i * 12, PIX_W, 12, SKY[i]);
    for(int i = 0; i < 14; i++) pix_px((i * 37 + 9) % PIX_W, (i * 23 + 3) % 40, 0xC0A8F0);

    /* 太陽：由黃到桃紅，下半部切成一條一條 */
    for(int y = -30; y <= 26; y++) {
        const int cut = y < 0 ? 0 : y / 8 + 1;
        if(cut && y % 7 < cut) continue;
        int half = 0;
        while((half + 1) * (half + 1) + y * y <= 30 * 30) half++;
        pix_hline(CX - half, CX + half, 42 + y, SUN[(y + 30) / 10]);
    }

    /* 地面：透視格線，橫線往前跑 */
    pix_fill(0, HORIZON, PIX_W, PIX_H - HORIZON, floor);
    for(int i = -8; i <= 8; i++)
        for(int y = HORIZON; y < PIX_H; y++) pix_px(CX + i * (6 + (y - HORIZON) * 22 / 52), y, 0x602080);
    for(int i = 0; i < 7; i++) {
        const int z = i * 4 + tick % 4;
        pix_hline(0, PIX_W - 1, HORIZON + z * z * 52 / (28 * 28), grid);
    }
    pix_hline(0, PIX_W - 1, HORIZON, 0xFF60D8);

    lv_snprintf(buf, sizeof(buf), "%02d:%02d", t->tm_hour, t->tm_min);
    const int x = (PIX_W - 95) / 2;
    pix_text(x + 2, 27, buf, 5, 0x401058);
    neon_text(x, 25, buf, 5, 0xF030A8, 0xFFFFFF);

    pix_fill(20, 88, 80, 17, floor);
    pix_rect(20, 88, 99, 104, cyan);
    pix_textz(25, 92, WEEKDAY[t->tm_wday], cyan);
    lv_snprintf(buf, sizeof(buf), "%02d.%02d", t->tm_mon + 1, t->tm_mday);
    neon_text(56, 92, buf, 2, 0x186080, cyan);
}

/* ---------- 3 風景 ---------- */
typedef struct { uint32_t sky[3], far, near, ground, text; } scene_t;
static const scene_t SCENE_DAY   = { { 0x78B8F0, 0xA0D0F8, 0xD0E8FC }, 0x88B8A0, 0x58A068, 0x408050, 0x203050 };
static const scene_t SCENE_DUSK  = { { 0x584080, 0xC86078, 0xF8A860 }, 0x805878, 0x504060, 0x382C48, 0xFFF4E0 };
static const scene_t SCENE_NIGHT = { { 0x0C1028, 0x141C40, 0x243058 }, 0x283458, 0x1C2844, 0x101830, 0xE8ECFF };

static void hills(int base, int height, int period, int shift, uint32_t rgb)
{
    for(int x = 0; x < PIX_W; x++) {
        const int wave = lv_trigo_sin((int16_t)(((x + shift) * 360 / period) % 360)) * height >> 15;
        pix_vline(x, base - wave, PIX_H - 1, rgb);
    }
}

static void tree(int x, int y, uint32_t rgb)
{
    for(int i = 0; i < 12; i++) pix_hline(x - i % 4 - i / 4, x + i % 4 + i / 4, y + i, rgb);
    pix_fill(x - 1, y + 12, 2, 4, rgb);
}

static void cloud(int x, int y, uint32_t rgb)
{
    pix_fill(x, y + 3, 18, 3, rgb);
    pix_fill(x + 3, y + 1, 11, 2, rgb);
    pix_fill(x + 6, y, 5, 1, rgb);
}

static watch_weather_t g_weather;

void watch_style_set_weather(const watch_weather_t * weather) { g_weather = *weather; }

static uint32_t mix(uint32_t a, uint32_t b, int percent)   /* percent＝b 佔多少 */
{
    uint32_t out = 0;
    for(int shift = 0; shift <= 16; shift += 8) {
        const int ca = a >> shift & 255, cb = b >> shift & 255;
        out |= (uint32_t)(ca + (cb - ca) * percent / 100) << shift;
    }
    return out;
}

/* 陰雨天：整片風景往灰色靠 */
static scene_t gloomy(const scene_t * s, uint32_t grey)
{
    scene_t out = *s;
    for(int i = 0; i < 3; i++) out.sky[i] = mix(s->sky[i], grey, 70);
    out.far = mix(s->far, grey, 45);
    out.near = mix(s->near, grey, 35);
    out.ground = mix(s->ground, grey, 20);
    return out;
}

static void draw_falling(watch_sky_t sky, int tick)
{
    for(int i = 0; i < 26; i++) {
        const int x = (i * 37 + 5) % PIX_W;
        if(sky == SKY_SNOW) {
            pix_px((x + (tick / 2 + i) % 3) % PIX_W, 58 + (i * i * 7 + i * 29 + tick) % 48, 0xFFFFFF);
        }
        else {
            const int y = 58 + (i * i * 7 + i * 29 + tick * 7) % 45;
            pix_vline(x, y, y + 3, 0x90C0F0);
        }
    }
}

static void draw_bolt(void)
{
    const uint32_t c = 0xFFF070;
    for(int i = 0; i < 8; i++) pix_fill(78 - i / 2, 66 + i, 3, 1, c);
    pix_fill(74, 74, 8, 2, c);
    for(int i = 0; i < 9; i++) pix_fill(78 - i / 2, 76 + i, 2, 1, c);
}

/* 月相角度：0 新月、90 上弦、180 滿月、270 下弦。用平均週期推算，跟實際通常差不到一天 */
static int moon_phase(const struct tm * t)
{
    const int64_t cycle = 2551443;          /* 29.53 天，秒 */
    const int64_t new_moon = 947182440;     /* 2000-01-06 18:14 UTC 是新月 */
    struct tm local = *t;
    const int64_t age = (((int64_t)mktime(&local) - new_moon) % cycle + cycle) % cycle;
    return (int)(age * 360 / cycle);
}

/* 北半球看到的樣子：上弦亮右邊，下弦亮左邊 */
static void draw_moon(int cx, int cy, int phase, uint32_t light, uint32_t dark)
{
    for(int y = -7; y <= 7; y++) {
        int half = 0;
        while((half + 1) * (half + 1) + y * y <= 7 * 7 + 3) half++;
        const int edge = half * lv_trigo_cos((int16_t)phase) / 32767;   /* 明暗交界 */
        pix_hline(cx - half, cx + half, cy + y, dark);
        if(phase < 180 && edge < half) pix_hline(cx + edge + (edge > 0), cx + half, cy + y, light);
        if(phase >= 180 && edge < half) pix_hline(cx - half, cx - edge - (edge > 0), cy + y, light);
    }
}

static void draw_scene(const struct tm * t, int tick)
{
    const int minutes = t->tm_hour * 60 + t->tm_min;
    const int rise = g_weather.valid ? g_weather.sunrise : 6 * 60;
    const int set = g_weather.valid ? g_weather.sunset : 18 * 60;
    const watch_sky_t sky = g_weather.valid ? g_weather.sky : SKY_CLEAR;
    const bool day = minutes >= rise && minutes < set;
    const bool dusk = LV_ABS(minutes - rise) < 60 || LV_ABS(minutes - set) < 60;
    const bool night = !day && !dusk;
    const bool covered = sky >= SKY_OVERCAST;   /* 看不到日月星星 */
    scene_t scene = dusk ? SCENE_DUSK : day ? SCENE_DAY : SCENE_NIGHT;
    if(covered) scene = gloomy(&scene, night ? 0x20242E : dusk ? 0x585868 : 0xA8B2BC);
    const scene_t * s = &scene;
    char buf[8];

    pix_fill(0, 0, PIX_W, 30, s->sky[0]);
    pix_fill(0, 30, PIX_W, 26, s->sky[1]);
    pix_fill(0, 56, PIX_W, PIX_H - 56, s->sky[2]);

    if(night && !covered) {
        static const uint8_t STARS[][2] = { { 8, 12 }, { 22, 52 }, { 33, 7 }, { 48, 58 }, { 60, 4 }, { 74, 54 },
                                            { 92, 8 }, { 108, 50 }, { 113, 20 }, { 5, 36 }, { 98, 62 }, { 14, 66 } };
        for(unsigned i = 0; i < sizeof(STARS) / sizeof(STARS[0]); i++)
            pix_px(STARS[i][0], STARS[i][1], (tick / 8 + i) % 4 ? 0xF8F8D0 : 0x7080A8);
    }

    /* 太陽從日出到日落、月亮從日落到日出，由左往右走一個弧 */
    const int span = day ? set - rise : 24 * 60 - (set - rise);
    const int along = day ? minutes - rise : (minutes - set + 24 * 60) % (24 * 60);
    const int sx = 8 + along * 104 / span;
    const int sy = 76 - (lv_trigo_sin((int16_t)(along * 180 / span)) * 14 >> 15);
    if(covered) {
        /* 被雲擋住 */
    }
    else if(day) {
        pix_ellipse(sx, sy, 8, 8, 0xFFE070, 0xFFC850);
    }
    else {
        draw_moon(sx, sy, moon_phase(t), 0xF8F0C8, mix(s->sky[2], 0xF8F0C8, 12));
    }
    if(!night || sky != SKY_CLEAR) {
        const uint32_t c = covered ? mix(s->sky[2], night ? 0x505868 : 0xFFFFFF, 40)
                         : night ? 0x485478 : dusk ? 0xE89888 : 0xF8FCFF;
        const int count = sky == SKY_CLEAR ? 2 : sky == SKY_CLOUDY ? 5 : 9;
        for(int i = 0; i < count; i++) cloud((tick / (16 + i % 3 * 8) + i * 80) % 150 - 20, 56 + i * 10 % 23, c);
    }

    hills(92, 7, 90, 20, s->far);
    hills(101, 5, 70, 0, s->near);
    tree(16, 86, s->ground);
    tree(28, 91, s->ground);
    tree(103, 88, s->ground);
    pix_fill(0, 107, PIX_W, 13, s->ground);

    if(sky == SKY_FOG)
        for(int i = 0; i < 9; i++) {
            const int x = (tick / 4 + i * 47) % 160 - 40;
            pix_fill(x, 72 + i * 4, 60, 2, mix(s->sky[2], 0xFFFFFF, night ? 15 : 45));
        }
    if(sky == SKY_RAIN || sky == SKY_STORM || sky == SKY_SNOW) draw_falling(sky, tick);
    if(sky == SKY_STORM && tick % 14 < 2) draw_bolt();
    if(g_weather.valid) {
        lv_snprintf(buf, sizeof(buf), "%dC", g_weather.temperature);
        pix_text(6, 111, buf, 1, 0xF4F4F4);
    }

    lv_snprintf(buf, sizeof(buf), "%02d:%02d", t->tm_hour, t->tm_min);
    pix_text((PIX_W - 95) / 2, 13, buf, 5, s->text);
    pix_textz(26, 42, WEEKDAY[t->tm_wday], s->text);
    lv_snprintf(buf, sizeof(buf), "%02d.%02d", t->tm_mon + 1, t->tm_mday);
    pix_text(54, 42, buf, 2, s->text);
}

void watch_style_draw(int style, const struct tm * t, int tick)
{
    if(style == 1) draw_minimal(t);
    else if(style == 2) draw_neon(t, tick);
    else draw_scene(t, tick);
}
