#include "notify_view.h"

#include <string.h>

#define CARD_WIDTH 448
#define CARD_TOP 20
#define PADDING 20
#define SHOW_MS 8000
#define MESSAGE_LINES 5
#define TEXT_MAX 512

static lv_obj_t * s_card;
static lv_timer_t * s_timer;

/** 讀一個 UTF-8 字，size 是它佔的位元組數；壞掉的位元組回 0，佔一個。 */
static uint32_t read_letter(const char * text, size_t * size)
{
    const uint8_t first = (uint8_t)text[0];
    *size = 1;
    if(first < 0x80) return first;
    const size_t need = first >= 0xF0 ? 4 : first >= 0xE0 ? 3 : first >= 0xC0 ? 2 : 0;
    if(need == 0) return 0;
    uint32_t letter = first & (0x7F >> need);
    for(size_t i = 1; i < need; i++) {
        if(((uint8_t)text[i] & 0xC0) != 0x80) return 0;   /* 結尾的 0 也會停在這裡 */
        letter = letter << 6 | ((uint8_t)text[i] & 0x3F);
    }
    *size = need;
    return letter;
}

/** 只留字型畫得出來的字，不然表情符號會變成方框。 */
static void keep_drawable(char * out, const char * text, const lv_font_t * font)
{
    size_t length = 0;
    size_t size;
    for(; *text != '\0'; text += size) {
        const uint32_t letter = read_letter(text, &size);
        if(length + size >= TEXT_MAX) break;
        lv_font_glyph_dsc_t glyph;
        const bool drawable = letter == '\n' ||
                              (letter >= ' ' && lv_font_get_glyph_dsc(font, &glyph, letter, 0) && !glyph.is_placeholder);
        if(!drawable) continue;
        memcpy(out + length, text, size);
        length += size;
    }
    out[length] = '\0';
}

static lv_obj_t * add_text(const char * text, const lv_font_t * font, uint32_t color, int lines)
{
    char shown[TEXT_MAX];
    keep_drawable(shown, text, font);
    const char * start = shown + strspn(shown, " \n");   /* 拿掉表情符號後，開頭可能剩空白 */
    if(*start == '\0') return NULL;
    lv_obj_t * label = lv_label_create(s_card);
    lv_obj_set_width(label, lv_pct(100));
    lv_obj_set_style_text_font(label, font, 0);
    lv_obj_set_style_text_color(label, lv_color_hex(color), 0);
    lv_obj_set_style_max_height(label, lines * lv_font_get_line_height(font), 0);
    lv_label_set_long_mode(label, LV_LABEL_LONG_MODE_DOTS);
    lv_label_set_text(label, start);
    return label;
}

static void on_timer(lv_timer_t * timer)
{
    LV_UNUSED(timer);
    notify_view_hide();
}

static void hide_later(void * unused)
{
    LV_UNUSED(unused);
    notify_view_hide();
}

static void on_click(lv_event_t * event)
{
    LV_UNUSED(event);
    lv_async_call(hide_later, NULL);   /* 不能在自己的事件裡刪自己 */
}

void notify_view_show(const notify_content_t * content, const lv_font_t * small, const lv_font_t * large)
{
    notify_view_hide();
    s_card = lv_obj_create(lv_layer_sys());   /* 板子的狀態列也在這層，後建立的才蓋得過它 */
    lv_obj_remove_style_all(s_card);
    lv_obj_set_size(s_card, CARD_WIDTH, LV_SIZE_CONTENT);
    lv_obj_align(s_card, LV_ALIGN_TOP_MID, 0, CARD_TOP);
    lv_obj_set_style_bg_color(s_card, lv_color_hex(0xFFFFFF), 0);   /* 頁面都是深色，亮底最顯眼 */
    lv_obj_set_style_bg_opa(s_card, LV_OPA_COVER, 0);
    lv_obj_set_style_border_color(s_card, lv_color_hex(0xFF9500), 0);
    lv_obj_set_style_border_width(s_card, 5, 0);
    lv_obj_set_style_radius(s_card, 28, 0);
    lv_obj_set_style_pad_all(s_card, PADDING, 0);
    lv_obj_set_style_pad_row(s_card, 8, 0);
    lv_obj_set_flex_flow(s_card, LV_FLEX_FLOW_COLUMN);
    lv_obj_add_flag(s_card, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_remove_flag(s_card, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_event_cb(s_card, on_click, LV_EVENT_CLICKED, NULL);

    add_text(content->app, small, 0xB34700, 1);
    add_text(content->title, large, 0x0044CC, 1);
    if(add_text(content->message, large, 0x000000, MESSAGE_LINES) == NULL && content->message[0] != '\0') {
        add_text("（表情符號或圖片）", small, 0x444444, 1);
    }
    if(!content->stay) s_timer = lv_timer_create(on_timer, SHOW_MS, NULL);
}

void notify_view_hide(void)
{
    if(s_card == NULL) return;
    lv_obj_delete(s_card);
    s_card = NULL;
    if(s_timer != NULL) lv_timer_delete(s_timer);
    s_timer = NULL;
}

bool notify_view_visible(void)
{
    return s_card != NULL;
}
