#include "lyrics.h"

#include <stdlib.h>
#include <string.h>

#define LINES_MAX 600   /* 資料來自網路，設上限 */

static bool is_digit(char c) { return c >= '0' && c <= '9'; }

/* 讀 [mm:ss]、[mm:ss.xx]、[mm:ss.xxx]。成功回傳 ] 後面的位置；其他標籤（[ar:歌手] 這類）回 NULL */
static const char * read_time(const char * p, uint32_t * ms)
{
    uint32_t minutes = 0, seconds = 0, fraction = 0, scale = 100;
    if(*p++ != '[' || !is_digit(*p)) return NULL;
    for(int i = 0; i < 3 && is_digit(*p); i++) minutes = minutes * 10 + (uint32_t)(*p++ - '0');
    if(*p++ != ':' || !is_digit(*p)) return NULL;
    for(int i = 0; i < 2 && is_digit(*p); i++) seconds = seconds * 10 + (uint32_t)(*p++ - '0');
    if(*p == '.' || *p == ':') {
        for(p++; is_digit(*p); p++) {
            fraction += (uint32_t)(*p - '0') * scale;
            scale /= 10;
        }
    }
    if(*p != ']') return NULL;
    *ms = (minutes * 60 + seconds) * 1000 + fraction;
    return p + 1;
}

static bool add_line(lyrics_t * out, uint32_t ms, const char * text)
{
    if(out->count >= LINES_MAX) return false;
    /* 同一句可以掛好幾個時間，順序不一定對，所以插到該在的位置 */
    int at = out->count;
    while(at > 0 && out->lines[at - 1].ms > ms) {
        out->lines[at] = out->lines[at - 1];
        at--;
    }
    out->lines[at].ms = ms;
    out->lines[at].text = text;
    out->count++;
    return true;
}

static void parse_line(lyrics_t * out, char * line)
{
    if(!out->synced) {
        add_line(out, 0, line);
        return;
    }
    uint32_t times[8];
    int count = 0;
    const char * p = line;
    const char * next;
    uint32_t ms;
    while((next = read_time(p, &ms)) != NULL) {
        if(count < 8) times[count++] = ms;
        p = next;
    }
    while(*p == ' ') p++;
    for(int i = 0; i < count; i++) add_line(out, times[i], p);
}

bool lyrics_parse(lyrics_t * out, const char * source, bool synced)
{
    memset(out, 0, sizeof(*out));
    if(source == NULL) return false;
    const size_t size = strlen(source) + 1;
    out->synced = synced;
    out->buffer = malloc(size);
    out->lines = malloc(LINES_MAX * sizeof(lyric_line_t));
    if(out->buffer == NULL || out->lines == NULL) {
        lyrics_free(out);
        return false;
    }
    memcpy(out->buffer, source, size);

    char * line = out->buffer;
    while(line != NULL) {
        char * end = strchr(line, '\n');
        if(end != NULL) *end = '\0';
        const size_t length = strlen(line);
        if(length > 0 && line[length - 1] == '\r') line[length - 1] = '\0';
        parse_line(out, line);
        line = end != NULL ? end + 1 : NULL;
    }

    bool has_text = false;
    for(int i = 0; i < out->count; i++) has_text = has_text || out->lines[i].text[0] != '\0';
    if(!has_text) lyrics_free(out);
    return has_text;
}

void lyrics_free(lyrics_t * lyrics)
{
    free(lyrics->buffer);
    free(lyrics->lines);
    memset(lyrics, 0, sizeof(*lyrics));
}

int lyrics_index(const lyrics_t * lyrics, uint32_t ms)
{
    int low = 0, high = lyrics->count;   /* 找第一個還沒到的，前一個就是現在這行 */
    while(low < high) {
        const int middle = (low + high) / 2;
        if(lyrics->lines[middle].ms <= ms) low = middle + 1;
        else high = middle;
    }
    return low - 1;
}
