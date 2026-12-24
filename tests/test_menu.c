// The entry of the game in the menu of the reader.
#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "menu.h"

#define CHECK(x) do { if (!(x)) { printf("FAIL line %d: %s\n", __LINE__, #x); return 1; } } while (0)
#define CALC "\"PB_Calc\":{\"path\":\"/ebrmain/bin/calc.app\"}"
#define VIEW(apps, games, general) "{\"applications\":{" CALC apps "},\"view\":{\"groups\":[{\"title\":\"@Games\",\"apps\":[\"PB_Chess\"" games "]}," \
    "{\"title\":\"@General\",\"apps\":[\"PB_Calc\"" general "]}]}}"

static int count(const char *s, const char *part) {
    int n = 0;
    while ((s = strstr(s, part))) { n++; s++; }
    return n;
}

static bool same(const char *path, const char *text) {
    char b[2000];
    FILE *f = fopen(path, "rb");
    if (!f) return false;
    b[fread(b, 1, sizeof b - 1, f)] = 0;
    fclose(f);
    return !strcmp(b, text);
}

int main(void) {
    // a new game goes among the general applications; the second time there is nothing to do
    char *out = menuWithGame(VIEW("", "", ""));
    CHECK(out && strstr(out, "applications/brogue/icon.bmp") && strstr(out, "applications/brogue/icon_f.bmp"));
    CHECK(strstr(out, "\"/mnt/ext1/applications/brogue.app\"") && strstr(out, "PB_Calc") && strstr(out, "PB_Chess"));
    CHECK(count(out, "\"U_brogue\"") == 2 && strstr(strstr(out, "@General"), "\"U_brogue\""));
    CHECK(!menuWithGame(out));
    free(out);

    // the entries of the firmware are replaced in their place, those of brogue-test go
    out = menuWithGame(VIEW(",\"UR_brogue\":{\"path\":\"x\"},\"UR_brogue-test\":{\"path\":\"y\"}", ",\"UR_brogue\",\"UR_brogue-test\"", ""));
    CHECK(out && !strstr(out, "UR_brogue") && count(out, "\"U_brogue\"") == 2);
    CHECK(strstr(out, "@General") > strstr(strstr(out, "@Games"), "\"U_brogue\""));
    free(out);

    // an entry of the market without an icon gets one, with an icon it stays
    out = menuWithGame(VIEW(",\"U_brogue\":{\"path\":\"p\",\"title\":\"Mine\"}", ",\"U_brogue\"", ""));
    CHECK(out && strstr(out, "Mine") && strstr(out, "icon_f.bmp") && count(out, "\"U_brogue\"") == 2);
    free(out);
#define MARKET ",\"U_brogue\":{\"path\":\"p\",\"title\":\"Brogue\",\"icon\":{\"path\":\"other.bmp\"}}"
    CHECK(!menuWithGame(VIEW(MARKET, "", ",\"U_brogue\"")));
    out = menuWithGame(VIEW(MARKET ",\"U_brogue-test\":{\"path\":\"p\"}", "", ",\"U_brogue\",\"U_brogue-test\""));
    CHECK(out && strstr(out, "other.bmp") && !strstr(out, "brogue-test") && !strstr(out, "applications/brogue/icon"));
    free(out);

    // another shape of the file: hands off
    static const char *const bad[] = {"", "{", "[]", "{}", "{\"applications\":{},\"view\":{\"groups\":[]}}", "{\"applications\":[],\"view\":{\"groups\":[{}]}}"};
    for (size_t i = 0; i < sizeof bad / sizeof *bad; i++) CHECK(!menuWithGame(bad[i]));

    char path[] = "/tmp/bp-menu-XXXXXX", backup[60];
    const int fd = mkstemp(path);
    const char *view = VIEW("", "", "");
    CHECK(fd >= 0 && write(fd, view, strlen(view)) == (ssize_t)strlen(view) && !close(fd));
    snprintf(backup, sizeof backup, "%s.brogue.bak", path);
    CHECK(fixMenu(path) && same(backup, view) && !same(path, view) && !fixMenu(path));
    remove(path);
    CHECK(!fixMenu(path) && access(path, F_OK));
    remove(backup);
    puts("menu: ok");
    return 0;
}
