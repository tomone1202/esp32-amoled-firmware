#include "notify_apps.h"

#include <string.h>

void notify_apps_reset(notify_apps_t * list)
{
    memset(list, 0, sizeof(*list));
    list->version = NOTIFY_APPS_VERSION;
}

size_t notify_apps_size(const notify_apps_t * list)
{
    return offsetof(notify_apps_t, apps) + list->count * sizeof(notify_app_t);
}

bool notify_apps_valid(const notify_apps_t * list, size_t size)
{
    if(size < offsetof(notify_apps_t, apps) || list->version != NOTIFY_APPS_VERSION) return false;
    if(list->count > NOTIFY_APPS_MAX || size != notify_apps_size(list)) return false;
    for(int i = 0; i < list->count; i++) {
        const notify_app_t * app = &list->apps[i];
        if(app->id[0] == '\0' || app->muted > 1) return false;
        if(memchr(app->id, 0, sizeof(app->id)) == NULL || memchr(app->name, 0, sizeof(app->name)) == NULL) return false;
    }
    return true;
}

notify_app_t * notify_apps_find(notify_apps_t * list, const char * id)
{
    for(int i = 0; i < list->count; i++) {
        if(strcmp(list->apps[i].id, id) == 0) return &list->apps[i];
    }
    return NULL;
}

static bool make_room(notify_apps_t * list)
{
    if(list->count < NOTIFY_APPS_MAX) return true;
    for(int i = 0; i < list->count; i++) {
        if(list->apps[i].muted) continue;
        list->count--;
        memmove(&list->apps[i], &list->apps[i + 1], (size_t)(list->count - i) * sizeof(notify_app_t));
        return true;
    }
    return false;
}

bool notify_apps_remember(notify_apps_t * list, const char * id, const char * name)
{
    if(id[0] == '\0' || strlen(id) > ANCS_APP_ID_MAX || strlen(name) > ANCS_APP_NAME_MAX) return false;
    notify_app_t * app = notify_apps_find(list, id);
    if(app != NULL) {
        if(strcmp(app->name, name) == 0) return false;
    } else {
        if(!make_room(list)) return false;
        app = &list->apps[list->count++];
        memset(app, 0, sizeof(*app));
        strcpy(app->id, id);
    }
    strcpy(app->name, name);
    return true;
}

int notify_apps_muted(const notify_apps_t * list)
{
    int muted = 0;
    for(int i = 0; i < list->count; i++) muted += list->apps[i].muted;
    return muted;
}
