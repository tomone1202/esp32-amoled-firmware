/* 把現成的點陣字放大來用。完整中文字庫最大只有 30 號，再放一套 40 號的要多 4 MB 以上，
 * 所以畫的時候才放大。 */
#pragma once

#include "lvgl.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    lv_font_t font;            /* 給 LVGL 用的就是這個 */
    const lv_font_t * base;
} scaled_font_t;

/** 放大成 4/3 倍（30 號變 40 號）。base 和 scaled 都要活得比用它的物件久。 */
const lv_font_t * scaled_font_init(scaled_font_t * scaled, const lv_font_t * base);

#ifdef __cplusplus
}
#endif
