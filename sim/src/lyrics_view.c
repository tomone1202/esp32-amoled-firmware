#include "lyrics_view.h"

#define SCREEN 480
#define MARGIN 24
#define TEXT_WIDTH (SCREEN - 2 * MARGIN)
#define LYRICS_TOP 92
#define LYRICS_HEIGHT 330
#define LINE_GAP 16
#define LYRICS_SCALE 341    /* 256＝原大；30px 的字放大成 40px 顯示，整套 40px 的中文字板子放不下 */
#define AROUND 3            /* 目前這行的前後各放幾行 */
#define SLOTS (2 * AROUND + 1)
#define BAR_Y 440

#define COLOR_NOW 0xFFFFFF
#define COLOR_NEAR 0x7C8698
#define COLOR_FAR 0x4A5262
#define COLOR_MUTED 0xA7B4C8
#define COLOR_ACCENT 0x1ED760
#define COLOR_TRACK 0x2A2F3A

static lv_obj_t * g_title;
static lv_obj_t * g_artist;
static lv_obj_t * g_box;              /* 歌詞區，超出的部分裁掉 */
static lv_obj_t * g_slots[SLOTS];     /* 只放看得到的幾行，換行時換字，不用整首都建出來 */
static lv_obj_t * g_message;
static lv_obj_t * g_bar;
static lv_obj_t * g_time;
static const lyrics_t * g_lyrics;
static uint32_t g_duration;
static int g_index;
static int g_second;
static bool g_playing;

static lv_obj_t * make_label(lv_obj_t * parent, const lv_font_t * font, uint32_t color)
{
    lv_obj_t * label = lv_label_create(parent);
    lv_label_set_text(label, "");
    lv_obj_set_style_text_font(label, font, 0);
    lv_obj_set_style_text_color(label, lv_color_hex(color), 0);
    lv_obj_set_width(label, TEXT_WIDTH);
    return label;
}

static void show(lv_obj_t * obj, bool visible)
{
    if(visible) lv_obj_remove_flag(obj, LV_OBJ_FLAG_HIDDEN);
    else lv_obj_add_flag(obj, LV_OBJ_FLAG_HIDDEN);
}

static lv_obj_t * plain_container(lv_obj_t * parent)
{
    lv_obj_t * obj = lv_obj_create(parent);
    lv_obj_remove_style_all(obj);
    lv_obj_remove_flag(obj, LV_OBJ_FLAG_CLICKABLE);
    return obj;
}

void lyrics_view_create(lv_obj_t * parent, const lv_font_t * small, const lv_font_t * large)
{
    lv_obj_remove_flag(parent, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_pad_all(parent, 0, 0);
    lv_obj_set_style_bg_color(parent, lv_color_black(), 0);
    lv_obj_set_style_bg_opa(parent, LV_OPA_COVER, 0);

    g_title = make_label(parent, small, COLOR_NOW);
    lv_label_set_long_mode(g_title, LV_LABEL_LONG_MODE_DOTS);
    lv_obj_set_height(g_title, lv_font_get_line_height(small));
    lv_obj_set_pos(g_title, MARGIN, 22);
    g_artist = make_label(parent, small, COLOR_MUTED);
    lv_label_set_long_mode(g_artist, LV_LABEL_LONG_MODE_DOTS);
    lv_obj_set_height(g_artist, lv_font_get_line_height(small));
    lv_obj_set_pos(g_artist, MARGIN, 52);

    g_box = plain_container(parent);
    lv_obj_set_size(g_box, SCREEN, LYRICS_HEIGHT);
    lv_obj_set_pos(g_box, 0, LYRICS_TOP);
    for(int i = 0; i < SLOTS; i++) {
        const int distance = LV_ABS(i - AROUND);
        g_slots[i] = make_label(g_box, large, distance == 0 ? COLOR_NOW : distance == 1 ? COLOR_NEAR : COLOR_FAR);
        lv_label_set_long_mode(g_slots[i], LV_LABEL_LONG_MODE_WRAP);
        lv_obj_set_x(g_slots[i], MARGIN);
        lv_obj_set_width(g_slots[i], TEXT_WIDTH * LV_SCALE_NONE / LYRICS_SCALE);   /* 放大後剛好是整個寬度 */
        lv_obj_set_style_transform_pivot_x(g_slots[i], 0, 0);
        lv_obj_set_style_transform_pivot_y(g_slots[i], 0, 0);
        lv_obj_set_style_transform_scale(g_slots[i], LYRICS_SCALE, 0);
    }

    g_message = make_label(parent, large, COLOR_MUTED);
    lv_obj_set_style_text_align(g_message, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_align(g_message, LV_ALIGN_TOP_MID, 0, LYRICS_TOP + LYRICS_HEIGHT / 2 - 20);

    g_bar = lv_bar_create(parent);
    lv_obj_remove_style_all(g_bar);
    lv_obj_set_size(g_bar, TEXT_WIDTH - 70, 4);
    lv_obj_set_pos(g_bar, MARGIN, BAR_Y);
    lv_obj_set_style_bg_color(g_bar, lv_color_hex(COLOR_TRACK), LV_PART_MAIN);
    lv_obj_set_style_bg_opa(g_bar, LV_OPA_COVER, LV_PART_MAIN);
    lv_obj_set_style_bg_opa(g_bar, LV_OPA_COVER, LV_PART_INDICATOR);
    lv_obj_set_style_radius(g_bar, 2, LV_PART_MAIN);
    lv_obj_set_style_radius(g_bar, 2, LV_PART_INDICATOR);

    g_time = make_label(parent, small, COLOR_MUTED);
    lv_obj_set_width(g_time, 64);
    lv_obj_set_style_text_align(g_time, LV_TEXT_ALIGN_RIGHT, 0);
    lv_obj_set_pos(g_time, SCREEN - MARGIN - 64, BAR_Y - lv_font_get_line_height(small) / 2 + 2);

    lyrics_view_set_song("", "", 0, "");
}

void lyrics_view_reset(void)
{
    g_title = g_artist = g_box = g_message = g_bar = g_time = NULL;
    for(int i = 0; i < SLOTS; i++) g_slots[i] = NULL;
    g_lyrics = NULL;
}

void lyrics_view_set_song(const char * title, const char * artist, uint32_t duration_ms, const char * message)
{
    if(g_box == NULL) return;
    g_lyrics = NULL;
    g_duration = duration_ms;
    g_index = -2;
    g_second = -1;
    lv_label_set_text(g_title, title);
    lv_label_set_text(g_artist, artist);
    lv_label_set_text(g_message, message);
    show(g_message, true);
    show(g_box, false);
    show(g_bar, duration_ms > 0);
    show(g_time, duration_ms > 0);
    lv_bar_set_range(g_bar, 0, duration_ms > 0 ? (int32_t)(duration_ms / 1000) : 1);
}

static const char * line_text(int index)
{
    if(index < 0 || index >= g_lyrics->count) return "";
    const char * text = g_lyrics->lines[index].text;
    return text[0] != '\0' ? text : "...";   /* 間奏 */
}

/* 目前這行放正中間，其他的往上、往下疊；一句太長會換成兩行，所以位置要照實際高度算 */
static void draw_lines(int index)
{
    int heights[SLOTS];
    for(int i = 0; i < SLOTS; i++) {
        lv_label_set_text(g_slots[i], line_text(index + i - AROUND));
        lv_obj_update_layout(g_slots[i]);
        heights[i] = lv_obj_get_height(g_slots[i]) * LYRICS_SCALE / LV_SCALE_NONE;
    }
    const int top = (LYRICS_HEIGHT - heights[AROUND]) / 2;
    lv_obj_set_y(g_slots[AROUND], top);
    for(int i = AROUND - 1, y = top; i >= 0; i--) {
        y -= heights[i] + LINE_GAP;
        lv_obj_set_y(g_slots[i], y);
    }
    for(int i = AROUND + 1, y = top + heights[AROUND] + LINE_GAP; i < SLOTS; i++) {
        lv_obj_set_y(g_slots[i], y);
        y += heights[i] + LINE_GAP;
    }
    /* 放不下整行的就不顯示，字才不會被切一半 */
    for(int i = 0; i < SLOTS; i++) {
        lv_obj_update_layout(g_slots[i]);
        const int y = lv_obj_get_y(g_slots[i]);
        show(g_slots[i], i == AROUND || (y >= 0 && y + heights[i] <= LYRICS_HEIGHT));
    }
}

void lyrics_view_set_lyrics(const lyrics_t * lyrics)
{
    if(g_box == NULL) return;
    g_lyrics = lyrics;
    g_index = -2;
    show(g_message, false);
    show(g_box, true);
}

/* 沒有對時間的歌詞：照播放進度大概往下捲 */
static int estimate_index(uint32_t ms)
{
    if(g_duration == 0) return 0;
    const uint64_t index = (uint64_t)ms * (uint32_t)g_lyrics->count / g_duration;
    return index < (uint64_t)g_lyrics->count ? (int)index : g_lyrics->count - 1;
}

void lyrics_view_set_position(uint32_t ms, bool playing)
{
    if(g_box == NULL) return;
    if(g_lyrics != NULL) {
        const int index = g_lyrics->synced ? lyrics_index(g_lyrics, ms) : estimate_index(ms);
        if(index != g_index) {
            g_index = index;
            draw_lines(index);
        }
    }
    const int second = (int)(ms / 1000);
    if(second == g_second && playing == g_playing) return;
    g_second = second;
    g_playing = playing;
    lv_bar_set_value(g_bar, second, LV_ANIM_OFF);
    lv_obj_set_style_bg_color(g_bar, lv_color_hex(playing ? COLOR_ACCENT : COLOR_MUTED), LV_PART_INDICATOR);
    lv_label_set_text_fmt(g_time, "%d:%02d", second / 60, second % 60);
}
