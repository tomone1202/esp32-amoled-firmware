/* 只給模擬器的示範畫面用。實作在 lyrics_demo.c。 */
#pragma once

#include "lvgl.h"

const lv_font_t * demo_load_font(int size);
void demo_save_shot(const char * folder, const char * name);   /* 存成 <folder>/<name>.bmp */
