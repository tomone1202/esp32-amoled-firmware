/* 歌詞畫面：歌名、歌手、歌詞、進度。只負責畫，歌曲資料由外面給。板子和模擬器共用。 */
#pragma once

#include "lvgl.h"
#include "lyrics.h"

#ifdef __cplusplus
extern "C" {
#endif

/** small 用在歌名、歌手；large 用在歌詞和訊息。兩個字型在畫面刪掉前都要有效。 */
void lyrics_view_create(lv_obj_t * parent, const lv_font_t * small, const lv_font_t * large);
/** 畫面物件被刪掉後呼叫。 */
void lyrics_view_reset(void);
/** 換歌。會清掉上一首的歌詞，中間先顯示 message。 */
void lyrics_view_set_song(const char * title, const char * artist, uint32_t duration_ms, const char * message);
/** 給歌詞。lyrics 要留到換歌或 lyrics_view_reset 之後才能釋放。 */
void lyrics_view_set_lyrics(const lyrics_t * lyrics);
/** 更新播放位置。同一行、同一秒不會重畫。 */
void lyrics_view_set_position(uint32_t ms, bool playing);

#ifdef __cplusplus
}
#endif
