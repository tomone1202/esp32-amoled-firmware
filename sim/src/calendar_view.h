/* 月曆畫面：一次一個月，上下滑換月。只負責畫，日期和假日由外面給。板子和模擬器共用。 */
#pragma once

#include "lvgl.h"
#include "holidays.h"

#ifdef __cplusplus
extern "C" {
#endif

/** parent 要是 480x480、可點擊。平常都用 large，節日太多放不下時才用 small。 */
void calendar_view_create(lv_obj_t * parent, const lv_font_t * small, const lv_font_t * large);
/** 換了一天才會重畫，並跳到今天那個月。 */
void calendar_view_set_today(int year, int month, int day);
/** 往後（正）或往前（負）翻幾個月。 */
void calendar_view_move(int months);
/** 正在看哪一年；外面照這個給假日。 */
int calendar_view_year(void);
/** data 要留到下次呼叫或畫面刪掉。沒有資料給 NULL，下方改顯示 message。 */
void calendar_view_set_holidays(const holiday_year_t * data, const char * message);

#ifdef __cplusplus
}
#endif
