/* 通知的 App 清單 */
#undef NDEBUG
#include <assert.h>
#include <stdio.h>
#include <string.h>

#include "notify_apps.h"

static notify_apps_t g_list;

static void fill(void)
{
    notify_apps_reset(&g_list);
    for(int i = 0; i < NOTIFY_APPS_MAX; i++) {
        char id[16];
        snprintf(id, sizeof(id), "app.%d", i);
        assert(notify_apps_remember(&g_list, id, "x"));
    }
}

static void test_remember(void)
{
    notify_apps_reset(&g_list);
    assert(notify_apps_find(&g_list, "com.a") == NULL);
    assert(notify_apps_remember(&g_list, "com.a", ""));
    assert(!notify_apps_remember(&g_list, "com.a", ""));   /* 沒變就不用再存 */
    notify_apps_find(&g_list, "com.a")->muted = 1;
    assert(notify_apps_remember(&g_list, "com.a", "A"));   /* 補上名稱，不會把開關改回來 */
    assert(g_list.count == 1 && g_list.apps[0].muted && strcmp(g_list.apps[0].name, "A") == 0);
    assert(!notify_apps_remember(&g_list, "", "A"));
}

static void test_full(void)
{
    fill();
    notify_apps_find(&g_list, "app.0")->muted = 1;
    assert(notify_apps_remember(&g_list, "new", "N"));
    assert(g_list.count == NOTIFY_APPS_MAX);
    assert(notify_apps_find(&g_list, "app.0")->muted);           /* 關掉的要留著 */
    assert(notify_apps_find(&g_list, "app.1") == NULL);
    assert(strcmp(g_list.apps[NOTIFY_APPS_MAX - 1].id, "new") == 0);
    for(int i = 0; i < g_list.count; i++) g_list.apps[i].muted = 1;
    assert(!notify_apps_remember(&g_list, "more", "M") && notify_apps_muted(&g_list) == NOTIFY_APPS_MAX);
}

static void test_saved(void)
{
    fill();
    const size_t size = notify_apps_size(&g_list);
    assert(size == sizeof(g_list) && notify_apps_valid(&g_list, size));
    assert(!notify_apps_valid(&g_list, size - 1));
    assert(!notify_apps_valid(&g_list, 0));
    memset(g_list.apps[3].name, 'a', sizeof(g_list.apps[3].name));   /* 沒有結尾 */
    assert(!notify_apps_valid(&g_list, size));
    fill();
    g_list.count = NOTIFY_APPS_MAX + 1;
    assert(!notify_apps_valid(&g_list, notify_apps_size(&g_list)));
    notify_apps_reset(&g_list);
    assert(notify_apps_valid(&g_list, notify_apps_size(&g_list)));
}

int main(void)
{
    test_remember();
    test_full();
    test_saved();
    puts("notify_apps ok");
    return 0;
}
