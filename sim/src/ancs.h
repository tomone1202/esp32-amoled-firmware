/* iPhone 通知（Apple Notification Center Service）的封包解讀。
 * 只有計算，不碰藍牙，板子和電腦測試共用。封包來自手機，長度一律先檢查。 */
#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define ANCS_APP_ID_MAX 128
#define ANCS_APP_NAME_MAX 48
#define ANCS_TITLE_MAX 96       /* 向手機要的長度上限，單位是位元組 */
#define ANCS_MESSAGE_MAX 384
#define ANCS_REQUEST_MAX (ANCS_APP_ID_MAX + 8)
#define ANCS_RESPONSE_MAX 768   /* 裝得下上面幾項加標頭 */

typedef enum { ANCS_ADDED, ANCS_MODIFIED, ANCS_REMOVED } ancs_event_id_t;

enum { ANCS_FLAG_PRE_EXISTING = 1 << 2 };   /* 連線前就在手機上的舊通知 */
enum { ANCS_CATEGORY_INCOMING_CALL = 1 };

typedef struct {
    uint8_t event;
    uint8_t flags;
    uint8_t category;
    uint32_t uid;
} ancs_event_t;

typedef struct {
    uint32_t uid;
    char app_id[ANCS_APP_ID_MAX + 1];
    char title[ANCS_TITLE_MAX + 1];
    char message[ANCS_MESSAGE_MAX + 1];
} ancs_notification_t;

/* 回應會拆成好幾包送來：每收到一包就重新解一次，直到不是 ANCS_MORE */
typedef enum { ANCS_MORE, ANCS_DONE, ANCS_INVALID } ancs_result_t;

bool ancs_parse_event(ancs_event_t * event, const uint8_t * data, size_t length);

/** 寫出要送給手機的要求，回傳長度；app_id 太長回 0。out 至少 ANCS_REQUEST_MAX。 */
size_t ancs_request_notification(uint8_t * out, uint32_t uid);
size_t ancs_request_app_name(uint8_t * out, const char * app_id);

ancs_result_t ancs_parse_notification(ancs_notification_t * out, const uint8_t * data, size_t length);
/** name 的大小是 ANCS_APP_NAME_MAX + 1。 */
ancs_result_t ancs_parse_app_name(char * name, const char * app_id, const uint8_t * data, size_t length);

#ifdef __cplusplus
}
#endif
