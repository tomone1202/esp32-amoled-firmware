/* 錶面上下滑時的畫面合成：從兩張 120x120 小圖直接放大、拼接、轉向，一次產生面板的 4 列。
 * 不經過 LVGL，也不碰硬體，電腦上能逐像素跟 LVGL 畫的比對。 */
#pragma once
#include <stdint.h>
#include <string.h>

#define SLIDE_SMALL 120
#define SLIDE_PX 4
#define SLIDE_FULL (SLIDE_SMALL * SLIDE_PX)
#define SLIDE_ROWS 4

/* 面板收高位元組在前的 RGB565 */
static inline uint16_t slide_swap(uint16_t c) { return (uint16_t)(c << 8 | c >> 8); }

/* 邏輯第 y 列屬於哪張小圖的哪一列。offset：目前這張的位移；side：隔壁在下面 1、上面 -1、沒有 0 */
static inline const uint16_t * slide_row(const uint16_t * cur, const uint16_t * next, int offset, int side, int y)
{
    int t = y - offset;
    const uint16_t * src = cur;
    if(side && (t < 0 || t >= SLIDE_FULL)) {
        t -= side * SLIDE_FULL;
        src = next;
    }
    return src + t / SLIDE_PX * SLIDE_SMALL;
}

/* 產生面板第 top 到 top+3 列（top 是 4 的倍數）。quarter：lv_display_rotation_t，0 到 3 */
static inline void slide_compose(uint16_t * out, const uint16_t * cur, const uint16_t * next,
                                 int offset, int side, int quarter, int top)
{
    if(quarter == 1 || quarter == 3) {   /* 面板的一列是邏輯的一行；4 列落在同一個小像素，內容一樣 */
        const int x = (quarter == 1 ? SLIDE_FULL - 1 - top : top) / SLIDE_PX;
        for(int i = 0; i < SLIDE_FULL; i++)
            out[i] = slide_swap(slide_row(cur, next, offset, side, quarter == 1 ? i : SLIDE_FULL - 1 - i)[x]);
        for(int r = 1; r < SLIDE_ROWS; r++) memcpy(out + r * SLIDE_FULL, out, SLIDE_FULL * sizeof(uint16_t));
        return;
    }
    const uint16_t * last = NULL;
    for(int r = 0; r < SLIDE_ROWS; r++, out += SLIDE_FULL) {
        const int y = quarter == 2 ? SLIDE_FULL - 1 - top - r : top + r;
        const uint16_t * src = slide_row(cur, next, offset, side, y);
        if(src == last) {
            memcpy(out, out - SLIDE_FULL, SLIDE_FULL * sizeof(uint16_t));
            continue;
        }
        last = src;
        for(int x = 0; x < SLIDE_SMALL; x++) {
            const uint16_t c = slide_swap(src[quarter == 2 ? SLIDE_SMALL - 1 - x : x]);
            uint16_t * p = out + x * SLIDE_PX;
            p[0] = p[1] = p[2] = p[3] = c;
        }
    }
}
