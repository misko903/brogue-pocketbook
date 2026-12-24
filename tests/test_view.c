#include <stdio.h>
#include <string.h>

#include "view.h"

static int failures;
#define CHECK(x) do { if (!(x)) { failures++; printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #x); } } while (0)

static Screen s;
static Layout l;

static void text(int x, int y, const char *t) { while (*t) s.cells[y][x++].ch = (unsigned char)*t++; }

int main(void) {
    // the cut-out follows the player and stays on the level at its edges
    s.playerX = 40; s.playerY = 14;
    layoutScreen(&s, 1072, 1448, &l);
    CHECK(l.shown.w >= 25 && l.shown.w <= 30 && l.shown.h >= 15);
    CHECK(l.shown.x <= MAP_X + 40 && l.shown.x + l.shown.w > MAP_X + 40);
    s.playerX = 0; s.playerY = 0;
    layoutScreen(&s, 1072, 1448, &l);
    CHECK(l.shown.x == MAP_X && l.shown.y == MAP_Y);
    s.playerX = MAP_W - 1; s.playerY = MAP_H - 1;
    layoutScreen(&s, 1072, 1448, &l);
    CHECK(l.shown.x + l.shown.w == MAP_X + MAP_W && l.shown.y + l.shown.h == MAP_Y + MAP_H);

    // the middle of every drawn cell leads back to it, on small and large displays
    const int sizes[3][2] = {{758, 1024}, {1072, 1448}, {1404, 1872}};
    for (int k = 0; k < 6; k++) {
        s.wholeMap = k >= 3;
        layoutScreen(&s, sizes[k % 3][0], sizes[k % 3][1], &l);
        CHECK(l.originX >= 0 && l.originX + l.shown.w * l.cellW <= l.width);
        CHECK(l.originY >= l.map.y && l.originY + l.shown.h * l.cellH <= l.status.y);
        for (int j = 0; j < l.shown.h; j++) {
            for (int i = 0; i < l.shown.w; i++) {
                const Tap t = tapAt(&l, l.originX + i * l.cellW + l.cellW / 2, l.originY + j * l.cellH + l.cellH / 2);
                CHECK(t.kind == TAP_CELL && t.x == l.shown.x + i && t.y == l.shown.y + j);
            }
        }
    }
    s.wholeMap = false;
    layoutScreen(&s, 1072, 1448, &l);

    // touches beside the map
    CHECK(tapAt(&l, 500, 10).kind == TAP_NOTHING);
    CHECK(tapAt(&l, -1, 700).kind == TAP_NOTHING);
    CHECK(tapAt(&l, 500, 5000).kind == TAP_NOTHING);
    CHECK(tapAt(&l, 10, 1447).button == BUTTON_PACK);
    CHECK(tapAt(&l, 1071, l.buttons.y).button == BUTTON_SEARCH);

    // a window fills the width, and one over the whole grid still fits
    for (int y = 5; y < 15; y++) for (int x = 40; x < 80; x++) s.cells[y][x].window = true;
    layoutScreen(&s, 1072, 1448, &l);
    CHECK(l.window && l.shown.x == 40 && l.shown.y == 5 && l.shown.w == 40 && l.shown.h == 10);
    CHECK(l.shown.w * l.cellW > 1000);
    CHECK(tapAt(&l, 500, l.buttons.y + 5).kind == TAP_OUTSIDE);
    CHECK(tapAt(&l, 500, l.map.y + 2).kind == TAP_OUTSIDE);
    for (int y = 0; y < GRID_H; y++) for (int x = 0; x < GRID_W; x++) s.cells[y][x].window = true;
    layoutScreen(&s, 1072, 1448, &l);
    CHECK(l.shown.w == GRID_W && l.shown.h == GRID_H && l.originX >= 0);
    CHECK(l.originY + l.shown.h * l.cellH <= l.status.y);
    memset(&s, 0, sizeof s);
    s.cells[GRID_H - 1][30].window = true;  // the buttons of the game under the map are not a window
    layoutScreen(&s, 1072, 1448, &l);
    CHECK(!l.window);

    char out[64];
    text(MAP_X, 0, "you see a rat.");
    text(MAP_X, 2, "it   bites");
    messageText(&s, out, sizeof out);
    CHECK(!strcmp(out, "you see a rat. it bites"));
    messageText(&s, out, 10);
    CHECK(strlen(out) < 10);

    const uint8_t dark[3] = {5, 5, 6}, light[3] = {60, 60, 60}, water[3] = {5, 10, 50};
    CHECK(paperShade(dark) == 255 && paperShade(light) == 255 && paperShade(water) < 215);

    uint8_t a[20] = {0}, b[20] = {0};
    Rect r;
    CHECK(!changedArea(a, b, 5, 4, &r));
    b[1 * 5 + 2] = 1; b[3 * 5 + 4] = 1;
    CHECK(changedArea(a, b, 5, 4, &r) && r.x == 2 && r.y == 1 && r.w == 3 && r.h == 3);

    printf(failures ? "%d failed\n" : "view: all passed\n", failures);
    return failures != 0;
}
