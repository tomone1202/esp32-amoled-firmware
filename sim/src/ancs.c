#include "ancs.h"

#include <string.h>

enum { COMMAND_NOTIFICATION = 0, COMMAND_APP = 1 };
enum { ATTRIBUTE_APP_ID = 0, ATTRIBUTE_TITLE = 1, ATTRIBUTE_MESSAGE = 3 };
enum { APP_ATTRIBUTE_NAME = 0 };

#define EVENT_LENGTH 8
#define UID_LENGTH 4
#define ATTRIBUTE_HEADER 3   /* 編號 1 位元組＋長度 2 位元組 */

static uint32_t read_uid(const uint8_t * data)
{
    return (uint32_t)data[0] | (uint32_t)data[1] << 8 | (uint32_t)data[2] << 16 | (uint32_t)data[3] << 24;
}

/** 手機照位元組數截斷，最後一個字可能只剩一半，要整個拿掉。 */
static size_t whole_characters(const uint8_t * text, size_t length)
{
    size_t start = length;
    while(start > 0 && length - start < 4) {
        const uint8_t byte = text[--start];
        if((byte & 0xC0) == 0x80) continue;
        const size_t need = byte < 0x80 ? 1 : byte < 0xE0 ? 2 : byte < 0xF0 ? 3 : 4;
        return length - start < need ? start : length;
    }
    return length;
}

static void copy_text(char * out, size_t max, const uint8_t * text, size_t length)
{
    const size_t kept = whole_characters(text, length < max ? length : max);
    memcpy(out, text, kept);
    out[kept] = '\0';
}

bool ancs_parse_event(ancs_event_t * event, const uint8_t * data, size_t length)
{
    if(length < EVENT_LENGTH || data[0] > ANCS_REMOVED) return false;
    event->event = data[0];
    event->flags = data[1];
    event->category = data[2];
    event->uid = read_uid(data + 4);
    return true;
}

size_t ancs_request_notification(uint8_t * out, uint32_t uid)
{
    const uint8_t request[] = {
        COMMAND_NOTIFICATION,
        (uint8_t)uid, (uint8_t)(uid >> 8), (uint8_t)(uid >> 16), (uint8_t)(uid >> 24),
        ATTRIBUTE_APP_ID,
        ATTRIBUTE_TITLE, ANCS_TITLE_MAX & 0xFF, ANCS_TITLE_MAX >> 8,
        ATTRIBUTE_MESSAGE, ANCS_MESSAGE_MAX & 0xFF, ANCS_MESSAGE_MAX >> 8,
    };
    memcpy(out, request, sizeof(request));
    return sizeof(request);
}

size_t ancs_request_app_name(uint8_t * out, const char * app_id)
{
    const size_t length = strlen(app_id);
    if(length == 0 || length > ANCS_APP_ID_MAX) return 0;
    out[0] = COMMAND_APP;
    memcpy(out + 1, app_id, length + 1);
    out[length + 2] = APP_ATTRIBUTE_NAME;
    return length + 3;
}

ancs_result_t ancs_parse_notification(ancs_notification_t * out, const uint8_t * data, size_t length)
{
    if(length == 0) return ANCS_MORE;
    if(data[0] != COMMAND_NOTIFICATION) return ANCS_INVALID;
    if(length < 1 + UID_LENGTH) return ANCS_MORE;
    memset(out, 0, sizeof(*out));
    out->uid = read_uid(data + 1);

    size_t at = 1 + UID_LENGTH;
    for(int received = 0; received < 3; received++) {
        if(length - at < ATTRIBUTE_HEADER) return ANCS_MORE;
        const uint8_t id = data[at];
        const size_t size = (size_t)data[at + 1] | (size_t)data[at + 2] << 8;
        at += ATTRIBUTE_HEADER;
        if(at + size > ANCS_RESPONSE_MAX) return ANCS_INVALID;
        if(length - at < size) return ANCS_MORE;
        if(id == ATTRIBUTE_APP_ID) copy_text(out->app_id, ANCS_APP_ID_MAX, data + at, size);
        else if(id == ATTRIBUTE_TITLE) copy_text(out->title, ANCS_TITLE_MAX, data + at, size);
        else if(id == ATTRIBUTE_MESSAGE) copy_text(out->message, ANCS_MESSAGE_MAX, data + at, size);
        else return ANCS_INVALID;
        at += size;
    }
    return ANCS_DONE;
}

ancs_result_t ancs_parse_app_name(char * name, const char * app_id, const uint8_t * data, size_t length)
{
    if(length == 0) return ANCS_MORE;
    if(data[0] != COMMAND_APP) return ANCS_INVALID;
    const size_t id_size = strlen(app_id) + 1;   /* 連結尾的 0 */
    const size_t seen = length - 1 < id_size ? length - 1 : id_size;
    if(memcmp(data + 1, app_id, seen) != 0) return ANCS_INVALID;
    const size_t at = 1 + id_size + ATTRIBUTE_HEADER;
    if(length < at) return ANCS_MORE;
    if(data[1 + id_size] != APP_ATTRIBUTE_NAME) return ANCS_INVALID;
    const size_t size = (size_t)data[at - 2] | (size_t)data[at - 1] << 8;
    if(at + size > ANCS_RESPONSE_MAX) return ANCS_INVALID;
    if(length - at < size) return ANCS_MORE;
    copy_text(name, ANCS_APP_NAME_MAX, data + at, size);
    return ANCS_DONE;
}
