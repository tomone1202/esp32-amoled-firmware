/* 只給模擬器用：從檔案讀假日，不連網路。
 *   main.exe calendar <2027.json>            可以上下滑
 *   main.exe calendar <2027.json> <資料夾>   把幾個狀態存成 BMP 就結束 */
#include <stdio.h>
#include <stdlib.h>

#include "calendar_view.h"
#include "demo.h"

static holiday_year_t g_holidays;

static bool load(const char * path, int year)
{
    FILE * file = fopen(path, "rb");
    if(file == NULL) return false;
    static char json[65536];
    const size_t length = fread(json, 1, sizeof(json) - 1, file);
    fclose(file);
    json[length] = '\0';
    return holidays_parse(&g_holidays, json, year);
}

/** 存完圖回 false，呼叫的人就結束程式。 */
bool calendar_demo_init(const char * path, const char * folder)
{
    calendar_view_create(lv_screen_active(), demo_load_font(20), demo_load_font(30));
    calendar_view_set_today(2027, 2, 18);
    if(path == NULL || !load(path, 2027)) {
        printf("read holidays failed\n");
        return false;
    }
    if(folder == NULL) {
        calendar_view_set_holidays(&g_holidays, NULL);
        return true;
    }
    calendar_view_set_holidays(NULL, "假日資料載入中");
    demo_save_shot(folder, "1-loading");
    calendar_view_set_holidays(&g_holidays, NULL);
    demo_save_shot(folder, "2-february");      /* 節日最多的月份 */
    calendar_view_move(8);
    demo_save_shot(folder, "3-october");       /* 名稱最長、六列 */
    calendar_view_move(-2);
    demo_save_shot(folder, "4-no-holiday");
    return false;
}
