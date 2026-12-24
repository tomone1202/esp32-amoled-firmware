/* 傳過通知的 App 清單，和要不要顯示。只記 App 名稱與編號，不記通知內容。
 * 只有計算，不碰藍牙和儲存，板子和電腦測試共用。 */
#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "ancs.h"

#ifdef __cplusplus
extern "C" {
#endif

#define NOTIFY_APPS_MAX 32
#define NOTIFY_APPS_VERSION 1   /* 改了下面的結構就要加一，舊的存檔會被丟掉 */

typedef struct {
    char id[ANCS_APP_ID_MAX + 1];
    char name[ANCS_APP_NAME_MAX + 1];   /* 手機沒給名稱時是空字串 */
    uint8_t muted;
} notify_app_t;

typedef struct {
    uint16_t version;
    uint16_t count;
    notify_app_t apps[NOTIFY_APPS_MAX];   /* 先傳過的在前面 */
} notify_apps_t;

void notify_apps_reset(notify_apps_t * list);
/** 存檔要寫的長度，只算到最後一個 App。 */
size_t notify_apps_size(const notify_apps_t * list);
/** 從存檔讀回來的內容能不能用。 */
bool notify_apps_valid(const notify_apps_t * list, size_t size);

/** 沒有回 NULL。 */
notify_app_t * notify_apps_find(notify_apps_t * list, const char * id);
/** 加一個 App，或更新名稱；新的預設會顯示。滿了就丟掉最早那個沒關掉的，全部都關掉就不記。回傳有沒有改到。 */
bool notify_apps_remember(notify_apps_t * list, const char * id, const char * name);
int notify_apps_muted(const notify_apps_t * list);

#ifdef __cplusplus
}
#endif
