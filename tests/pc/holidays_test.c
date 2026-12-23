/* 假日資料解讀與日期計算。參數：2026.json 2027.json */
#undef NDEBUG
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "holidays.h"

static char g_json[65536];
static holiday_year_t g_year;

static void load(const char * path)
{
    FILE * file = fopen(path, "rb");
    assert(file != NULL);
    g_json[fread(g_json, 1, sizeof(g_json) - 1, file)] = '\0';
    fclose(file);
}

static void test_days_off(void)
{
    int off = 0;
    for(int month = 1; month <= 12; month++) {
        for(int day = 1; day <= calendar_days_in_month(2027, month); day++) off += g_year.off[month - 1][day - 1];
    }
    assert(off == 121);   /* 直接數原始資料的 isHoliday 也是 121 天 */
}

/** 跟 C 標準函式算的比對 100 年。 */
static void test_dates(void)
{
    for(int year = 2000; year < 2100; year++) {
        for(int month = 1; month <= 12; month++) {
            const int last = calendar_days_in_month(year, month);
            struct tm date = {.tm_year = year - 1900, .tm_mon = month - 1, .tm_mday = last, .tm_hour = 12};
            mktime(&date);
            assert(date.tm_mon == month - 1 && date.tm_wday == calendar_weekday(year, month, last));
        }
    }
}

/** 網路來的資料可能壞掉：不管怎麼壞都不能當機。 */
static void test_broken_data(void)
{
    assert(!holidays_parse(&g_year, "", 2027));
    assert(!holidays_parse(&g_year, "[]", 2027));
    const size_t length = strlen(g_json);
    char * broken = malloc(length + 1);
    assert(broken != NULL);
    srand(1);
    for(int round = 0; round < 3000; round++) {
        memcpy(broken, g_json, length + 1);
        for(int i = 0; i < 5; i++) broken[(size_t)rand() % length] = (char)(rand() % 256);
        broken[(size_t)rand() % (length + 1)] = '\0';
        holidays_parse(&g_year, broken, 2027);
    }
    free(broken);
}

int main(int argc, char ** argv)
{
    assert(argc == 3);
    load(argv[1]);
    assert(holidays_parse(&g_year, g_json, 2026));
    assert(!holidays_parse(&g_year, g_json, 2027));   /* 年份不對就不收 */
    load(argv[2]);
    assert(holidays_parse(&g_year, g_json, 2027));
    test_days_off();
    test_dates();
    test_broken_data();
    puts("holidays ok");
    return 0;
}
