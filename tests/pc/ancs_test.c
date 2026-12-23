/* iPhone 通知封包的解讀 */
#undef NDEBUG
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "ancs.h"

static uint8_t g_content[ANCS_RESPONSE_MAX] = {0, 0x78, 0x56, 0x34, 0x12};
static size_t g_content_length = 5;

static size_t attribute(uint8_t * out, uint8_t id, const char * text, size_t size)
{
    out[0] = id;
    out[1] = (uint8_t)size;
    out[2] = (uint8_t)(size >> 8);
    memcpy(out + 3, text, size);
    return size + 3;
}

static void test_event(void)
{
    const uint8_t data[8] = {0, 4, 1, 1, 0x78, 0x56, 0x34, 0x12};
    ancs_event_t event;
    assert(ancs_parse_event(&event, data, 8));
    assert(event.uid == 0x12345678 && event.category == ANCS_CATEGORY_INCOMING_CALL);
    assert(event.flags & ANCS_FLAG_PRE_EXISTING);
    assert(!ancs_parse_event(&event, data, 7));
}

static void test_requests(void)
{
    uint8_t request[ANCS_REQUEST_MAX];
    assert(ancs_request_notification(request, 0x12345678) == 12 && request[1] == 0x78);
    assert(ancs_request_app_name(request, "com.a") == 8 && memcmp(request, "\1com.a\0\0", 8) == 0);
    char app_id[ANCS_APP_ID_MAX + 2];
    memset(app_id, 'a', sizeof(app_id));
    app_id[ANCS_APP_ID_MAX + 1] = '\0';
    assert(ancs_request_app_name(request, app_id) == 0);
    app_id[ANCS_APP_ID_MAX] = '\0';
    assert(ancs_request_app_name(request, app_id) <= sizeof(request));
}

/** 手機會把回應拆成好幾包：收齊之前都要回「還沒完」。 */
static void test_content(void)
{
    g_content_length += attribute(g_content + g_content_length, 0, "com.a", 5);
    g_content_length += attribute(g_content + g_content_length, 1, "媽媽", 5);   /* 第二個字被截掉一個位元組 */
    g_content_length += attribute(g_content + g_content_length, 3, "晚餐吃什麼", 15);
    ancs_notification_t note;
    for(size_t i = 0; i < g_content_length; i++) assert(ancs_parse_notification(&note, g_content, i) == ANCS_MORE);
    assert(ancs_parse_notification(&note, g_content, g_content_length) == ANCS_DONE);
    assert(note.uid == 0x12345678 && strcmp(note.app_id, "com.a") == 0);
    assert(strcmp(note.title, "媽") == 0 && strcmp(note.message, "晚餐吃什麼") == 0);
}

static void test_app_name(void)
{
    char name[ANCS_APP_NAME_MAX + 1];
    uint8_t data[64] = "\1com.a";
    const size_t length = 7 + attribute(data + 7, 0, "訊息", 6);
    for(size_t i = 0; i < length; i++) assert(ancs_parse_app_name(name, "com.a", data, i) == ANCS_MORE);
    assert(ancs_parse_app_name(name, "com.a", data, length) == ANCS_DONE && strcmp(name, "訊息") == 0);
    assert(ancs_parse_app_name(name, "com.b", data, length) == ANCS_INVALID);
}

static void test_broken_data(void)
{
    ancs_notification_t note;
    char name[ANCS_APP_NAME_MAX + 1];
    srand(1);
    for(int round = 0; round < 200000; round++) {
        const size_t size = (size_t)rand() % (ANCS_RESPONSE_MAX + 1);
        uint8_t * noise = malloc(size ? size : 1);
        assert(noise != NULL);
        for(size_t i = 0; i < size; i++) noise[i] = (uint8_t)(rand() % 4 ? g_content[i % g_content_length] : rand());
        ancs_parse_notification(&note, noise, size);
        ancs_parse_app_name(name, "com.a", noise, size);
        assert(strlen(note.title) <= ANCS_TITLE_MAX && strlen(note.message) <= ANCS_MESSAGE_MAX);
        free(noise);
    }
}

int main(void)
{
    test_event();
    test_requests();
    test_content();
    test_app_name();
    test_broken_data();
    puts("ancs ok");
    return 0;
}
