/* 歌詞資料：解讀 LRC（每行前面有時間的歌詞），找出現在唱到哪一行。不碰畫面和網路，電腦上也能測。 */
#pragma once

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    uint32_t ms;        /* 這一行開始的時間；沒有對時間的歌詞是 0 */
    const char * text;  /* 指到 buffer 裡；間奏是空字串 */
} lyric_line_t;

typedef struct {
    char * buffer;
    lyric_line_t * lines;
    int count;
    bool synced;
} lyrics_t;

/** 解讀歌詞。synced：source 是 LRC；否則每行照原樣。沒有任何一行可用或記憶體不夠時回 false，out 是空的。 */
bool lyrics_parse(lyrics_t * out, const char * source, bool synced);
void lyrics_free(lyrics_t * lyrics);
/** 這個時間唱到第幾行；還沒開始唱是 -1。 */
int lyrics_index(const lyrics_t * lyrics, uint32_t ms);

#ifdef __cplusplus
}
#endif
