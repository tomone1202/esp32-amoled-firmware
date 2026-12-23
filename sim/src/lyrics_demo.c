/* 只給模擬器用：不連網路，用自編的歌詞看畫面。
 *   main.exe lyrics           像真的在播一樣往下跑
 *   main.exe lyrics <資料夾>  把幾個狀態存成 BMP 就結束
 * 字型借 Windows 的微軟正黑體，板子上是另一套，粗細會有點不同。 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "demo.h"
#include "lyrics_view.h"

#define DURATION 215000

static const char LRC[] =
    "[00:02.00]夜裡的燈一盞一盞亮起來\n"
    "[00:05.00]我把今天慢慢收進口袋\n"
    "[00:08.00]\n"
    "[00:11.00]風從窗邊經過\n"
    "[00:14.00]帶走桌上沒有寫完的那一封信還有一點點冷掉的咖啡\n"
    "[00:18.00]諒解有時候比較慢\n"
    "[00:21.00]But the morning always finds a way\n"
    "[00:24.00]ゆっくり歩いて帰ろう\n"
    "[00:27.00]천천히 걸어가자\n"
    "[00:30.00]明天見\n";

static lyrics_t g_lyrics;
static uint32_t g_start;

const lv_font_t * demo_load_font(int size)
{
    static void * data;
    static size_t length;
    if(data == NULL) {
        FILE * file = fopen("C:/Windows/Fonts/msjh.ttc", "rb");
        if(file == NULL) return &lv_font_montserrat_20;
        fseek(file, 0, SEEK_END);
        length = (size_t)ftell(file);
        fseek(file, 0, SEEK_SET);
        data = malloc(length);
        if(data != NULL && fread(data, 1, length, file) != length) length = 0;
        fclose(file);
    }
    const lv_font_t * font = data != NULL ? lv_tiny_ttf_create_data(data, length, size) : NULL;
    return font != NULL ? font : &lv_font_montserrat_20;
}

void demo_save_shot(const char * folder, const char * name)
{
    lv_obj_t * overlay = lv_layer_sys();   /* 截圖一次只能拍一層，有彈出卡片就拍卡片那層 */
    lv_obj_t * layer = lv_obj_get_child_count(overlay) > 0 ? overlay : lv_screen_active();
    lv_draw_buf_t * shot = lv_snapshot_take(layer, LV_COLOR_FORMAT_XRGB8888);
    if(shot == NULL) {
        printf("%s: snapshot failed\n", name);
        return;
    }
    char path[512];
    snprintf(path, sizeof(path), "%s/%s.bmp", folder, name);
    FILE * file = fopen(path, "wb");
    if(file != NULL) {
        const int32_t w = shot->header.w, h = -(int32_t)shot->header.h;   /* 負的高度＝由上往下存 */
        const uint32_t size = (uint32_t)(w * -h * 4), total = size + 54, offset = 54, info = 40;
        uint8_t header[54] = {'B', 'M'};
        memcpy(header + 2, &total, 4);
        memcpy(header + 10, &offset, 4);
        memcpy(header + 14, &info, 4);
        memcpy(header + 18, &w, 4);
        memcpy(header + 22, &h, 4);
        header[26] = 1;
        header[28] = 32;
        fwrite(header, 1, sizeof(header), file);
        for(int32_t y = 0; y < -h; y++) fwrite(shot->data + y * shot->header.stride, 4, (size_t)w, file);
        fclose(file);
    }
    lv_draw_buf_destroy(shot);
}

static void play_cb(lv_timer_t * timer)
{
    (void)timer;
    lyrics_view_set_position(lv_tick_elaps(g_start), true);
}

static void save_all(const char * folder)
{
    const char * title = "慢慢走回家", * artist = "示範樂團";
    lyrics_view_set_song(title, artist, DURATION, "找歌詞中");
    lyrics_view_set_position(500, true);
    demo_save_shot(folder, "1-loading");
    lyrics_view_set_lyrics(&g_lyrics);
    lyrics_view_set_position(6000, true);
    demo_save_shot(folder, "2-start");
    lyrics_view_set_position(15000, true);
    demo_save_shot(folder, "3-long-line");
    lyrics_view_set_position(24500, false);
    demo_save_shot(folder, "4-languages-paused");
    lyrics_view_set_song("A Very Long Song Title That Does Not Fit On One Line (Remastered)", artist, DURATION, "找不到歌詞");
    lyrics_view_set_position(61000, true);
    demo_save_shot(folder, "5-not-found");
    lyrics_view_set_song("", "", 0, "Spotify 沒有在播放");
    demo_save_shot(folder, "6-idle");
}

/** 存完圖回 false，呼叫的人就結束程式。 */
bool lyrics_demo_init(const char * folder)
{
    lyrics_view_create(lv_screen_active(), demo_load_font(20), demo_load_font(30));
    if(!lyrics_parse(&g_lyrics, LRC, true)) return false;
    if(folder != NULL) {
        save_all(folder);
        return false;
    }
    lyrics_view_set_song("慢慢走回家", "示範樂團", DURATION, "找歌詞中");
    lyrics_view_set_lyrics(&g_lyrics);
    g_start = lv_tick_get();
    lv_timer_create(play_cb, 100, NULL);
    return true;
}
