/* 120x120 邏輯畫布的像素繪圖小工具（顯示時放大 4 倍）。錶面與遊戲共用。 */
#pragma once
#include <stdbool.h>
#include <stdint.h>
#include "lvgl/lvgl.h"

#define PIX_W 120
#define PIX_H 120
#define PIX_SCALE 4
#define PIX_NONE 0xFFFFFFFFu

/* 一頁的畫布：small 是 120x120 的繪圖目標，big 是放大 4 倍、直接給 LVGL 顯示的 480x480。
 * fine_text：文字不跟著放大 4 倍，改用 13x13 的像素字放大 2 倍，筆畫多的字才看得懂。
 * 整個執行期都留著；板子放外部記憶體，內部的留給 Wi-Fi 與語音。 */
typedef struct { lv_draw_buf_t small, big; bool fine_text; uint32_t band_hash[15]; } pix_view_t;
bool pix_view_init(pix_view_t * v, bool fine_text);
/* 每一格開始畫之前呼叫 */
void pix_begin(pix_view_t * v);
/* 畫完一格後呼叫：只重畫有變的地方。整頁重畫會卡住 LVGL 執行緒，手勢就讀不到 */
void pix_present(lv_obj_t * canvas, pix_view_t * v);
void pix_px(int x, int y, uint32_t rgb);
void pix_fill(int x, int y, int w, int h, uint32_t rgb);
void pix_hline(int x0, int x1, int y, uint32_t rgb);
void pix_vline(int x, int y0, int y1, uint32_t rgb);
void pix_rect(int x0, int y0, int x1, int y1, uint32_t rgb);
void pix_ellipse(int cx, int cy, int rx, int ry, uint32_t top, uint32_t bottom);
void pix_text(int x, int y, const char * s, int scale, uint32_t rgb);
int pix_text_w(const char * s, int scale);
void pix_text_center(int y, const char * s, int scale, uint32_t rgb);
void pix_sprite(int x, int y, const char * const * rows, int n);
uint32_t pix_pal(char c);
lv_obj_t * pix_canvas_create(lv_obj_t * parent, pix_view_t * v);
void pix_textz(int x, int y, const char * s, uint32_t rgb);
int pix_textz_w(const char * s);
void pix_textz_center(int y, const char * s, uint32_t rgb);
