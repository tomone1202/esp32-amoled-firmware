#include "holidays.h"

#include <stdio.h>
#include <string.h>

static bool is_leap(int year)
{
    return (year % 4 == 0 && year % 100 != 0) || year % 400 == 0;
}

int calendar_days_in_month(int year, int month)
{
    static const int days[] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
    return month == 2 && is_leap(year) ? 29 : days[month - 1];
}

int calendar_weekday(int year, int month, int day)
{
    static const int shift[] = {0, 3, 2, 5, 0, 3, 5, 1, 4, 6, 2, 4};
    if(month < 3) year--;
    return (year + year / 4 - year / 100 + year / 400 + shift[month - 1] + day) % 7;
}

/* 從 at 往後找 "key":，回傳值的開頭；超過 end 就是這一筆沒有 */
static const char * value_of(const char * at, const char * end, const char * key)
{
    const char * found = strstr(at, key);
    if(found == NULL || (end != NULL && found >= end)) return NULL;
    found += strlen(key);
    while(*found == ' ' || *found == ':' || *found == '\n' || *found == '\r' || *found == '\t') found++;
    return found;
}

/* 回傳名稱位置加 1；沒有名稱或放不下回 0 */
static uint8_t add_name(holiday_year_t * out, const char * text)
{
    if(text == NULL || *text != '"') return 0;
    const char * end = strchr(++text, '"');
    if(end == NULL || end == text) return 0;
    size_t length = (size_t)(end - text);
    if(length >= HOLIDAY_NAME_SIZE) {
        length = HOLIDAY_NAME_SIZE - 1;
        while(length > 0 && ((uint8_t)text[length] & 0xC0) == 0x80) length--;   /* 不要切在一個字中間 */
    }
    for(int i = 0; i < HOLIDAY_NAMES_MAX; i++) {
        char * name = out->names[i];
        if(name[0] == '\0') memcpy(name, text, length);   /* out 先清成 0，結尾已經有了 */
        if(strlen(name) == length && memcmp(name, text, length) == 0) return (uint8_t)(i + 1);
    }
    return 0;
}

bool holidays_parse(holiday_year_t * out, const char * json, int year)
{
    memset(out, 0, sizeof(*out));
    out->year = year;
    bool seen[12][31] = {{false}};
    int count = 0;
    const char * date = value_of(json, NULL, "\"date\"");
    while(date != NULL) {
        const char * next = value_of(date, NULL, "\"date\"");
        int y, m, d;
        if(sscanf(date, "\"%4d%2d%2d\"", &y, &m, &d) != 3 || y != year || m < 1 || m > 12 ||
           d < 1 || d > calendar_days_in_month(year, m)) return false;
        const char * off = value_of(date, next, "\"isHoliday\"");
        if(off == NULL) return false;
        out->off[m - 1][d - 1] = strncmp(off, "true", 4) == 0;
        out->name[m - 1][d - 1] = add_name(out, value_of(date, next, "\"description\""));
        if(!seen[m - 1][d - 1]) count++;
        seen[m - 1][d - 1] = true;
        date = next;
    }
    return count == (is_leap(year) ? 366 : 365);
}
