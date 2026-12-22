/* 錶面的其他樣式（第 0 款「對戰」在 app_ui.c）。畫在目前 pix_begin 的畫布上。 */
#pragma once
#include <stdbool.h>
#include <time.h>

#define WATCH_STYLE_COUNT 4   /* 含第 0 款 */

typedef enum { SKY_CLEAR, SKY_CLOUDY, SKY_OVERCAST, SKY_FOG, SKY_RAIN, SKY_SNOW, SKY_STORM } watch_sky_t;
typedef struct {
    bool valid;            /* false＝不知道天氣：風景款只看時間 */
    watch_sky_t sky;
    int temperature;       /* 攝氏 */
    int sunrise, sunset;   /* 當天第幾分鐘 */
} watch_weather_t;

void watch_style_set_weather(const watch_weather_t * weather);
void watch_style_draw(int style, const struct tm * t, int battery, int tick);
