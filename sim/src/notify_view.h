/* 手機通知的彈出卡片，蓋在所有頁面和 App 上面。只負責畫，板子和模擬器共用。
 * 都要在 LVGL 執行緒呼叫。 */
#pragma once

#include <stdbool.h>

#include "lvgl.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    const char * app;       /* 哪個 App 傳的 */
    const char * title;     /* 誰傳的；沒有給空字串 */
    const char * message;
    bool stay;              /* 來電、配對碼：不會自己消失 */
} notify_content_t;

/** 顯示一則通知，取代正在顯示的。內容會複製一份。字型沒有的字（多半是表情符號）不畫。 */
void notify_view_show(const notify_content_t * content, const lv_font_t * small, const lv_font_t * large);
void notify_view_hide(void);
bool notify_view_visible(void);

#ifdef __cplusplus
}
#endif
