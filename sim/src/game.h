/* 搜打撤＋掉寶遊戲：掛在 tileview 的一頁上。 */
#pragma once
#include <stdbool.h>
#include "lvgl/lvgl.h"

void game_init(lv_obj_t * tile);
void game_set_active(bool on);
/* 板子 App 關閉時呼叫：立刻存檔、停計時器。畫布由外面刪，再次 game_init 會接著玩。 */
void game_close(void);
