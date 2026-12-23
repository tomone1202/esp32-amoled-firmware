#include "calendar_view.h"

#include <stdio.h>
#include <stdlib.h>

#define COLOR_TEXT   lv_color_hex(0xE8EAED)
#define COLOR_DIM    lv_color_hex(0x8A9099)
#define COLOR_OFF    lv_color_hex(0xFF6B6B)
#define COLOR_TODAY  lv_color_hex(0x2F6FED)

#define SCREEN 480
#define CELL_W 66
#define GRID_X ((SCREEN - 7 * CELL_W) / 2)
#define GRID_Y 86
#define LIST_W 460
#define SWIPE_MIN 60    /* 上下滑超過這個距離才換月 */

static lv_obj_t * g_title;
static lv_obj_t * g_grid;
static lv_obj_t * g_list;
static const lv_font_t * g_small, * g_large;
static int g_cell_h;                        /* 這個月有幾列就分多高，字才放得最大 */
static const holiday_year_t * g_data;
static const char * g_message;
static int g_year, g_month;                 /* 正在看的月份 */
static int g_today_year, g_today_month, g_today_day;
static lv_point_t g_press;

static const holiday_year_t * data_of_year(void)
{
    return g_data != NULL && g_data->year == g_year ? g_data : NULL;
}

static bool is_off(int day)
{
    const holiday_year_t * data = data_of_year();
    if(data != NULL) return data->off[g_month - 1][day - 1];
    const int weekday = calendar_weekday(g_year, g_month, day);
    return weekday == 0 || weekday == 6;
}

static const char * name_of(int day)
{
    const holiday_year_t * data = data_of_year();
    const int index = data != NULL ? data->name[g_month - 1][day - 1] : 0;
    return index > 0 ? data->names[index - 1] : NULL;
}

/* 整個月畫在同一個物件上，比 42 個標籤省記憶體也快 */
static void draw_grid(lv_event_t * e)
{
    lv_layer_t * layer = lv_event_get_layer(e);
    lv_area_t box;
    lv_obj_get_coords(g_grid, &box);
    const int first = calendar_weekday(g_year, g_month, 1);
    const int days = calendar_days_in_month(g_year, g_month);
    for(int day = 1; day <= days; day++) {
        const int cell = first + day - 1;
        lv_area_t area;
        area.x1 = box.x1 + cell % 7 * CELL_W;
        area.y1 = box.y1 + cell / 7 * g_cell_h;
        area.x2 = area.x1 + CELL_W - 1;
        area.y2 = area.y1 + g_cell_h - 1;

        const bool today = g_year == g_today_year && g_month == g_today_month && day == g_today_day;
        if(today) {
            lv_draw_rect_dsc_t rect;
            lv_draw_rect_dsc_init(&rect);
            rect.bg_color = COLOR_TODAY;
            rect.radius = 12;
            const lv_area_t back = {area.x1 + 5, area.y1 + 1, area.x2 - 5, area.y2 - 1};
            lv_draw_rect(layer, &rect, &back);
        }
        if(name_of(day) != NULL) {   /* 有名稱的日子在數字下面點一點，跟普通週末分開 */
            lv_draw_rect_dsc_t dot;
            lv_draw_rect_dsc_init(&dot);
            dot.bg_color = today ? lv_color_white() : COLOR_OFF;
            dot.radius = LV_RADIUS_CIRCLE;
            const int32_t x = (area.x1 + area.x2) / 2;
            const lv_area_t spot = {x - 3, area.y2 - 9, x + 2, area.y2 - 4};
            lv_draw_rect(layer, &dot, &spot);
        }

        char text[12];
        lv_snprintf(text, sizeof(text), "%d", day);
        lv_draw_label_dsc_t label;
        lv_draw_label_dsc_init(&label);
        label.font = &lv_font_montserrat_32;
        label.color = today ? lv_color_white() : is_off(day) ? COLOR_OFF : COLOR_TEXT;
        label.align = LV_TEXT_ALIGN_CENTER;
        label.text = text;
        label.text_local = 1;
        area.y1 += (g_cell_h - lv_font_get_line_height(label.font)) / 2 - 3;   /* 往上一點，下面留給小點 */
        lv_draw_label(layer, &label, &area);
    }
}

static void add_item(const char * text, lv_color_t color)
{
    lv_obj_t * label = lv_label_create(g_list);
    lv_label_set_text(label, text);
    lv_obj_set_style_text_color(label, color, 0);
    lv_point_t size;
    lv_text_get_size(&size, text, g_large, 0, 0, LV_COORD_MAX, LV_TEXT_FLAG_NONE);
    if(size.x > LIST_W) lv_obj_set_style_text_font(label, g_small, 0);   /* 一行放不下的長名稱 */
}

/* 下方列出這個月的節日；連續幾天同名的併成「6-8 春節」 */
static void fill_list(void)
{
    lv_obj_clean(g_list);
    if(data_of_year() == NULL) {
        add_item(g_message != NULL ? g_message : "", COLOR_DIM);
        return;
    }
    const int days = calendar_days_in_month(g_year, g_month);
    bool any = false;
    for(int day = 1; day <= days; day++) {
        const char * name = name_of(day);
        if(name == NULL) continue;
        const int start = day;
        while(day < days && name_of(day + 1) == name) day++;
        char text[HOLIDAY_NAME_SIZE + 16];
        if(day > start) snprintf(text, sizeof(text), "%d-%d %s", start, day, name);
        else snprintf(text, sizeof(text), "%d %s", start, name);
        add_item(text, COLOR_TEXT);
        any = true;
    }
    if(!any) add_item("這個月沒有國定假日", COLOR_DIM);
}

static void refresh(void)
{
    lv_label_set_text_fmt(g_title, "%d 年 %d 月", g_year, g_month);
    const int rows = (calendar_weekday(g_year, g_month, 1) + calendar_days_in_month(g_year, g_month) + 6) / 7;
    g_cell_h = rows == 6 ? 48 : 58;
    lv_obj_set_height(g_grid, rows * g_cell_h);
    lv_obj_invalidate(g_grid);

    const int top = GRID_Y + rows * g_cell_h + 4;
    lv_obj_set_y(g_list, top);
    lv_obj_set_height(g_list, SCREEN - top);
    lv_obj_set_style_text_font(g_list, g_large, 0);
    fill_list();
    lv_obj_update_layout(g_list);
    if(lv_obj_get_scroll_bottom(g_list) > 0) lv_obj_set_style_text_font(g_list, g_small, 0);   /* 放不下就用小字 */
}

static void press_cb(lv_event_t * e)
{
    (void)e;
    lv_indev_get_point(lv_indev_active(), &g_press);
}

static void release_cb(lv_event_t * e)
{
    (void)e;
    lv_point_t now;
    lv_indev_get_point(lv_indev_active(), &now);
    const int dx = now.x - g_press.x, dy = now.y - g_press.y;
    if(abs(dy) >= SWIPE_MIN && abs(dy) > abs(dx)) calendar_view_move(dy < 0 ? 1 : -1);
}

static lv_obj_t * plain(lv_obj_t * parent, int x, int y, int w, int h)
{
    lv_obj_t * obj = lv_obj_create(parent);
    lv_obj_remove_style_all(obj);
    lv_obj_set_pos(obj, x, y);
    lv_obj_set_size(obj, w, h);
    lv_obj_remove_flag(obj, LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_SCROLLABLE);   /* 觸控都交給 parent */
    return obj;
}

void calendar_view_create(lv_obj_t * parent, const lv_font_t * small, const lv_font_t * large)
{
    static const char * const week[] = {"日", "一", "二", "三", "四", "五", "六"};
    g_data = NULL;
    g_message = NULL;
    g_today_year = g_today_month = g_today_day = 0;
    g_year = 2026;
    g_month = 1;

    lv_obj_set_style_bg_color(parent, lv_color_black(), 0);
    lv_obj_set_style_text_font(parent, large, 0);
    g_small = small;
    g_large = large;
    g_title = lv_label_create(parent);
    lv_obj_set_style_text_color(g_title, COLOR_TEXT, 0);
    lv_obj_align(g_title, LV_ALIGN_TOP_MID, 0, 8);

    for(int i = 0; i < 7; i++) {
        lv_obj_t * label = lv_label_create(parent);
        lv_label_set_text(label, week[i]);
        lv_obj_set_style_text_color(label, i == 0 || i == 6 ? COLOR_OFF : COLOR_DIM, 0);
        lv_obj_set_style_text_align(label, LV_TEXT_ALIGN_CENTER, 0);
        lv_obj_set_width(label, CELL_W);
        lv_obj_set_pos(label, GRID_X + i * CELL_W, 47);
    }

    g_grid = plain(parent, GRID_X, GRID_Y, 7 * CELL_W, 0);   /* 高度和下方清單的位置在 refresh 決定 */
    lv_obj_add_event_cb(g_grid, draw_grid, LV_EVENT_DRAW_MAIN, NULL);

    g_list = plain(parent, (SCREEN - LIST_W) / 2, 0, LIST_W, 0);
    lv_obj_set_flex_flow(g_list, LV_FLEX_FLOW_ROW_WRAP);
    lv_obj_set_flex_align(g_list, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_START);
    lv_obj_set_style_pad_column(g_list, 20, 0);
    lv_obj_set_style_pad_row(g_list, 0, 0);

    lv_obj_add_event_cb(parent, press_cb, LV_EVENT_PRESSED, NULL);
    lv_obj_add_event_cb(parent, release_cb, LV_EVENT_RELEASED, NULL);
    refresh();
}

void calendar_view_set_today(int year, int month, int day)
{
    if(year == g_today_year && month == g_today_month && day == g_today_day) return;
    g_today_year = g_year = year;
    g_today_month = g_month = month;
    g_today_day = day;
    refresh();
}

void calendar_view_move(int months)
{
    const int total = g_year * 12 + g_month - 1 + months;
    g_year = total / 12;
    g_month = total % 12 + 1;
    refresh();
}

int calendar_view_year(void)
{
    return g_year;
}

void calendar_view_set_holidays(const holiday_year_t * data, const char * message)
{
    g_data = data;
    g_message = message;
    refresh();
}
