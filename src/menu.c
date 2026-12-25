#define _GNU_SOURCE
#include "menu.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "cJSON.h"

// The same names as in the market. "UR_..." is the entry that the firmware makes for a program it has found.
#define GAME       "U_brogue"
#define FOUND_GAME "UR_brogue"

enum { MAX_SIZE = 4 * 1024 * 1024 };

static cJSON *item(const cJSON *object, const char *key) { return cJSON_GetObjectItemCaseSensitive(object, key); }

static int indexOf(const cJSON *list, const char *id) {
    int i = 0;
    const cJSON *a;
    cJSON_ArrayForEach(a, list) {
        if (cJSON_IsString(a) && !strcmp(a->valuestring, id)) return i;
        i++;
    }
    return -1;
}

static bool takeOut(cJSON *apps, cJSON *groups, const char *id) {
    bool changed = item(apps, id) != NULL;
    cJSON_DeleteItemFromObjectCaseSensitive(apps, id);
    cJSON *group;
    cJSON_ArrayForEach(group, groups) {
        cJSON *list = item(group, "apps");
        for (int i; (i = indexOf(list, id)) >= 0; changed = true) cJSON_DeleteItemFromArray(list, i);
    }
    return changed;
}

static void addIcon(cJSON *entry, const char *key, const char *path) {
    cJSON_DeleteItemFromObjectCaseSensitive(entry, key);
    cJSON_AddStringToObject(cJSON_AddObjectToObject(entry, key), "path", path);  // icons need a relative path
}

static cJSON *groupApps(const cJSON *groups, const char *name) {
    const cJSON *group;
    cJSON_ArrayForEach(group, groups) {
        const cJSON *title = item(group, "title");
        cJSON *list = item(group, "apps");
        if (cJSON_IsArray(list) && cJSON_IsString(title) && !strcmp(title->valuestring, name)) return list;
    }
    return NULL;
}

// The entry of the game is listed in some group: where the firmware had it, or in "@Games", "@General", or the first one.
static bool listGame(cJSON *groups) {
    cJSON *group;
    cJSON_ArrayForEach(group, groups) if (indexOf(item(group, "apps"), GAME) >= 0) return false;
    cJSON_ArrayForEach(group, groups) {
        cJSON *list = item(group, "apps");
        const int i = indexOf(list, FOUND_GAME);
        if (i >= 0) {
            cJSON_ReplaceItemInArray(list, i, cJSON_CreateString(GAME));
            return true;
        }
    }
    cJSON *target = groupApps(groups, "@Games");
    if (!target) target = groupApps(groups, "@General");
    if (!target) target = item(cJSON_GetArrayItem(groups, 0), "apps");
    if (!cJSON_IsArray(target)) return false;
    cJSON_AddItemToArray(target, cJSON_CreateString(GAME));
    return true;
}

static bool moveToGames(cJSON *groups) {
    cJSON *games = groupApps(groups, "@Games"), *general = groupApps(groups, "@General");
    const int i = indexOf(general, GAME);
    if (!games || i < 0) return false;
    cJSON_AddItemToArray(games, cJSON_DetachItemFromArray(general, i));
    return true;
}

char *menuWithGame(const char *viewJson, bool move, bool *hasGames) {
    *hasGames = false;
    cJSON *root = cJSON_Parse(viewJson);
    cJSON *apps = item(root, "applications"), *groups = item(item(root, "view"), "groups");
    char *out = NULL;
    if (cJSON_IsObject(apps) && cJSON_IsArray(groups) && cJSON_GetArraySize(groups) > 0) {
        bool changed = takeOut(apps, groups, "U_brogue-test");
        changed |= takeOut(apps, groups, "UR_brogue-test");
        cJSON *game = item(apps, GAME);
        if (!cJSON_IsObject(game)) {
            cJSON_DeleteItemFromObjectCaseSensitive(apps, GAME);
            game = cJSON_AddObjectToObject(apps, GAME);
            cJSON_AddStringToObject(game, "path", "/mnt/ext1/applications/brogue.app");
            cJSON_AddStringToObject(game, "title", "Brogue");
        }
        if (!cJSON_IsObject(item(game, "icon"))) {  // the market may have given it another one
            addIcon(game, "icon", "applications/brogue/icon.bmp");
            addIcon(game, "focused_icon", "applications/brogue/icon_f.bmp");
            changed = true;
        }
        changed |= listGame(groups);
        changed |= takeOut(apps, groups, FOUND_GAME);  // or the game would be shown twice
        if (move) changed |= moveToGames(groups);
        *hasGames = groupApps(groups, "@Games") != NULL;
        if (changed) out = cJSON_Print(root);
    }
    cJSON_Delete(root);
    return out;
}

static char *readText(const char *path) {
    FILE *f = fopen(path, "rb");
    if (!f) return NULL;
    char *text = NULL;
    if (!fseek(f, 0, SEEK_END)) {
        const long size = ftell(f);
        rewind(f);
        if (size > 0 && size <= MAX_SIZE) text = malloc((size_t)size + 1);
        if (text && fread(text, 1, (size_t)size, f) != (size_t)size) {
            free(text);
            text = NULL;
        }
        if (text) text[size] = 0;
    }
    fclose(f);
    return text;
}

// Never leaves a half of the file: the menu of the reader depends on it.
static bool writeText(const char *path, const char *text) {
    char fresh[512];
    if (snprintf(fresh, sizeof fresh, "%s.brogue.new", path) >= (int)sizeof fresh) return false;
    FILE *f = fopen(fresh, "wb");
    if (!f) return false;
    bool ok = fputs(text, f) >= 0;
    ok = !fflush(f) && !fsync(fileno(f)) && ok;
    if (fclose(f)) ok = false;
    if (ok && !rename(fresh, path)) return true;
    remove(fresh);
    return false;
}

bool fixMenu(const char *path, const char *movedMark) {
    char backup[512];
    bool hasGames = false;
    const bool move = access(movedMark, F_OK) != 0;
    char *text = readText(path), *changed = text ? menuWithGame(text, move, &hasGames) : NULL;
    snprintf(backup, sizeof backup, "%s.brogue.bak", path);
    const bool ok = changed && (!access(backup, F_OK) || writeText(backup, text)) && writeText(path, changed);
    if (move && hasGames && (ok || !changed)) {
        FILE *mark = fopen(movedMark, "w");
        if (mark) fclose(mark);
    }
    free(changed);
    free(text);
    return ok;
}
