/* 只給模擬器用：在月曆上面疊通知卡片。
 *   main.exe notify            點一下關掉，過幾秒跳下一則
 *   main.exe notify <資料夾>   每一則存成 BMP 就結束 */
#include "calendar_view.h"
#include "demo.h"
#include "notify_view.h"
#include "scaled_font.h"

static const notify_content_t SAMPLES[] = {
    {"訊息", "媽媽", "晚上要回來吃飯嗎？", false},
    {"LINE", "週末爬山團（12）", "小林：明天早上七點在捷運站二號出口集合，記得帶水和雨衣，天氣預報說下午可能會下雨，走慢一點沒關係，大家到齊再一起出發，中午在山頂吃飯糰。", false},
    {"電話", "王先生", "來電", true},
    {"Instagram", "", "😀👍 有人喜歡你的相片", false},
    {"訊息", "小美", "😀😀", false},
    {"藍牙配對", "042917", "在手機輸入這組號碼", true},
};

static const lv_font_t * g_small;
static const lv_font_t * g_large;

static void show_next(lv_timer_t * timer)
{
    static size_t next;
    LV_UNUSED(timer);
    if(notify_view_visible()) return;
    notify_view_show(&SAMPLES[next++ % (sizeof(SAMPLES) / sizeof(SAMPLES[0]))], g_small, g_large);
}

/** 存完圖回 false，呼叫的人就結束程式。 */
bool notify_demo_init(const char * folder)
{
    static scaled_font_t scaled;
    g_small = demo_load_font(30);
    g_large = scaled_font_init(&scaled, g_small);
    calendar_view_create(lv_screen_active(), demo_load_font(20), g_small);
    calendar_view_set_today(2027, 2, 18);
    if(folder == NULL) {
        lv_timer_create(show_next, 1500, NULL);
        return true;
    }
    for(size_t i = 0; i < sizeof(SAMPLES) / sizeof(SAMPLES[0]); i++) {
        const char name[] = {(char)('1' + i), '\0'};
        notify_view_show(&SAMPLES[i], g_small, g_large);
        demo_save_shot(folder, name);
    }
    return false;
}
