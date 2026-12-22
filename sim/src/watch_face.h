/* 像素錶面：模擬器放在 tileview 第 0 頁，板子放在桌面右滑出來的那一頁。實作在 app_ui.c。 */
#pragma once
#include <stdbool.h>
#include "lvgl/lvgl.h"

#ifdef __cplusplus
extern "C" {
#endif

void watch_face_create(lv_obj_t * parent);   /* parent 要是 480x480、可點擊 */
void watch_face_set_active(bool on);         /* 看不到時設 false，不重畫 */
/* 滑動時直接把兩張 120x120 小圖送上螢幕，不經過 LVGL（合成在 slide_compose.h）。
 * 回傳 false＝沒畫成，改由 LVGL 畫。模擬器不設，照樣用 LVGL。 */
typedef bool (*watch_direct_draw_t)(const uint16_t * cur, const uint16_t * next, int offset, int side);
void watch_face_set_direct_draw(watch_direct_draw_t draw);
void watch_face_set_battery(int pct);        /* 0-100；小於 0 = 不知道，顯示空條 */

#ifdef __cplusplus
}
#endif
