/* 一年份的台灣放假日。資料格式是 github.com/ruyut/TaiwanCalendar 的 JSON。板子和模擬器共用。 */
#pragma once

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define HOLIDAY_NAMES_MAX 48
#define HOLIDAY_NAME_SIZE 64

typedef struct {
    int year;
    bool off[12][31];        /* 放假；週末補班會是 false */
    uint8_t name[12][31];    /* 0 = 沒有名稱，其他是 names 的位置加 1 */
    char names[HOLIDAY_NAMES_MAX][HOLIDAY_NAME_SIZE];
} holiday_year_t;

/** 不是完整的這一年就回 false，out 不能用。 */
bool holidays_parse(holiday_year_t * out, const char * json, int year);

int calendar_days_in_month(int year, int month);   /* month 1-12 */
int calendar_weekday(int year, int month, int day); /* 0 = 星期日 */

#ifdef __cplusplus
}
#endif
