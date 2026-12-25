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

static bool hasGames;
static char *menu(const char *view) { return menuWithGame(view, false, &hasGames); }

int main(void) {
    // a new game goes among the games; the second time there is nothing to do
    char *out = menu(VIEW("", "", ""));
    CHECK(out && strstr(out, "applications/brogue/icon.bmp") && strstr(out, "applications/brogue/icon_f.bmp"));
    CHECK(strstr(out, "\"/mnt/ext1/applications/brogue.app\"") && strstr(out, "PB_Calc") && strstr(out, "PB_Chess"));
    CHECK(count(out, "\"U_brogue\"") == 2 && !strstr(strstr(out, "@General"), "\"U_brogue\"") && hasGames);
    CHECK(!menu(out));
    free(out);

    // the entries of the firmware are replaced in their place, those of brogue-test go
    out = menu(VIEW(",\"UR_brogue\":{\"path\":\"x\"},\"UR_brogue-test\":{\"path\":\"y\"}", ",\"UR_brogue\",\"UR_brogue-test\"", ""));
    CHECK(out && !strstr(out, "UR_brogue") && count(out, "\"U_brogue\"") == 2);
    CHECK(strstr(out, "@General") > strstr(strstr(out, "@Games"), "\"U_brogue\""));
    free(out);

    // an entry of the market without an icon gets one, with an icon it stays
    out = menu(VIEW(",\"U_brogue\":{\"path\":\"p\",\"title\":\"Mine\"}", ",\"U_brogue\"", ""));
    CHECK(out && strstr(out, "Mine") && strstr(out, "icon_f.bmp") && count(out, "\"U_brogue\"") == 2);
    free(out);
#define MARKET ",\"U_brogue\":{\"path\":\"p\",\"title\":\"Brogue\",\"icon\":{\"path\":\"other.bmp\"}}"
    CHECK(!menu(VIEW(MARKET, "", ",\"U_brogue\"")));
    out = menu(VIEW(MARKET ",\"U_brogue-test\":{\"path\":\"p\"}", "", ",\"U_brogue\",\"U_brogue-test\""));
    CHECK(out && strstr(out, "other.bmp") && !strstr(out, "brogue-test") && !strstr(out, "applications/brogue/icon"));
    free(out);

    // from the general applications it moves among the games, from elsewhere or without such a group it does not
    out = menuWithGame(VIEW(MARKET, "", ",\"U_brogue\""), true, &hasGames);
    CHECK(out && hasGames && count(out, "\"U_brogue\"") == 2 && !strstr(strstr(out, "@General"), "\"U_brogue\"") && strstr(out, "other.bmp"));
    CHECK(!menuWithGame(out, true, &hasGames));
    free(out);
#define ONLY(group) "{\"applications\":{" CALC MARKET "},\"view\":{\"groups\":[{\"title\":\"@Games\",\"apps\":[]},{\"title\":\"" group "\",\"apps\":[\"U_brogue\"]}]}}"
    CHECK(!menuWithGame(ONLY("Mine"), true, &hasGames) && hasGames);
    CHECK(!menuWithGame("{\"applications\":{" CALC MARKET "},\"view\":{\"groups\":[{\"title\":\"@General\",\"apps\":[\"U_brogue\"]}]}}", true, &hasGames) && !hasGames);

    // another shape of the file: hands off
    static const char *const bad[] = {"", "{", "[]", "{}", "{\"applications\":{},\"view\":{\"groups\":[]}}", "{\"applications\":[],\"view\":{\"groups\":[{}]}}"};
    for (size_t i = 0; i < sizeof bad / sizeof *bad; i++) CHECK(!menu(bad[i]));

    char path[] = "/tmp/bp-menu-XXXXXX", backup[60];
    const int fd = mkstemp(path);
    const char *view = VIEW("", "", "");
    CHECK(fd >= 0 && write(fd, view, strlen(view)) == (ssize_t)strlen(view) && !close(fd));
    snprintf(backup, sizeof backup, "%s.brogue.bak", path);
    char mark[60];
    snprintf(mark, sizeof mark, "%s.moved", path);
    CHECK(fixMenu(path, mark) && same(backup, view) && !same(path, view) && !fixMenu(path, mark) && !access(mark, F_OK));
    // only once: the player has put it back among the general applications
    const char *back = VIEW(MARKET, "", ",\"U_brogue\"");
    FILE *f = fopen(path, "wb");
    CHECK(f && fputs(back, f) >= 0 && !fclose(f));
    CHECK(!fixMenu(path, mark) && same(path, back));
    remove(mark);
    CHECK(fixMenu(path, mark) && !same(path, back) && !access(mark, F_OK));
    remove(path); remove(mark);
    CHECK(!fixMenu(path, mark) && access(path, F_OK) && access(mark, F_OK));
    remove(backup);
    puts("menu: ok");
    return 0;
}
