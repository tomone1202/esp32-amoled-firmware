#include "scaled_font.h"

#define UP 4
#define DOWN 3

static int32_t scale(int32_t value)
{
    const int32_t half = value < 0 ? -DOWN / 2 : DOWN / 2;
    return (value * UP + half) / DOWN;
}

static int32_t scale_up(int32_t value)
{
    return (value * UP + DOWN - 1) / DOWN;
}

static bool get_dsc(const lv_font_t * font, lv_font_glyph_dsc_t * out, uint32_t letter, uint32_t next)
{
    const scaled_font_t * scaled = font->dsc;
    lv_font_glyph_dsc_t glyph;
    if(!lv_font_get_glyph_dsc(scaled->base, &glyph, letter, next) || glyph.is_placeholder) return false;
    out->adv_w = (uint16_t)scale(glyph.adv_w);
    out->box_w = (uint16_t)scale_up(glyph.box_w);
    out->box_h = (uint16_t)scale_up(glyph.box_h);
    out->ofs_x = (int16_t)scale(glyph.ofs_x);
    out->ofs_y = (int16_t)scale(glyph.ofs_y);
    out->stride = 0;
    out->format = LV_FONT_GLYPH_FORMAT_A8;
    out->is_placeholder = false;
    out->gid.index = letter;   /* 取圖時要用字碼回頭找原本的字 */
    return true;
}

/** 目的地第 at 個像素對到原圖的哪裡：回傳左邊那格，weight 是右邊那格佔幾分之 256。 */
static int32_t source_at(int32_t at, int32_t size, int32_t * weight)
{
    int32_t position = ((2 * at + 1) * DOWN * 128) / UP - 128;   /* 對齊像素中心 */
    if(position < 0) position = 0;
    if(position > (size - 1) * 256) position = (size - 1) * 256;
    *weight = position & 0xFF;
    return position >> 8;
}

static void enlarge(const lv_draw_buf_t * from, int32_t width, int32_t height, lv_draw_buf_t * to, int32_t to_width,
                    int32_t to_height)
{
    for(int32_t y = 0; y < to_height; y++) {
        int32_t down;
        const int32_t row = source_at(y, height, &down);
        const uint8_t * upper = from->data + row * from->header.stride;
        const uint8_t * lower = row + 1 < height ? upper + from->header.stride : upper;
        uint8_t * out = to->data + y * to->header.stride;
        for(int32_t x = 0; x < to_width; x++) {
            int32_t right;
            const int32_t column = source_at(x, width, &right);
            const int32_t beside = column + 1 < width ? column + 1 : column;
            const int32_t top = upper[column] * (256 - right) + upper[beside] * right;
            const int32_t bottom = lower[column] * (256 - right) + lower[beside] * right;
            out[x] = (uint8_t)((top * (256 - down) + bottom * down) >> 16);
        }
    }
}

static const void * get_bitmap(lv_font_glyph_dsc_t * dsc, lv_draw_buf_t * out)
{
    const scaled_font_t * scaled = dsc->resolved_font->dsc;
    lv_font_glyph_dsc_t glyph;
    if(out == NULL || !lv_font_get_glyph_dsc(scaled->base, &glyph, dsc->gid.index, 0)) return NULL;
    if(glyph.box_w == 0 || glyph.box_h == 0) return NULL;
    lv_draw_buf_t * original = lv_draw_buf_create(glyph.box_w, glyph.box_h, LV_COLOR_FORMAT_A8, LV_STRIDE_AUTO);
    if(original == NULL) return NULL;
    const lv_draw_buf_t * drawn = lv_font_get_glyph_bitmap(&glyph, original);
    if(drawn != NULL) enlarge(drawn, glyph.box_w, glyph.box_h, out, dsc->box_w, dsc->box_h);
    lv_font_glyph_release_draw_data(&glyph);
    lv_draw_buf_destroy(original);
    if(drawn == NULL) return NULL;
    lv_draw_buf_flush_cache(out, NULL);
    return out;
}

const lv_font_t * scaled_font_init(scaled_font_t * scaled, const lv_font_t * base)
{
    lv_memzero(scaled, sizeof(*scaled));
    scaled->base = base;
    scaled->font.get_glyph_dsc = get_dsc;
    scaled->font.get_glyph_bitmap = get_bitmap;
    scaled->font.line_height = scale_up(lv_font_get_line_height(base));
    scaled->font.base_line = scale(base->base_line);
    scaled->font.kerning = base->kerning;
    scaled->font.dsc = scaled;
    return &scaled->font;
}
