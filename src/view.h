// Layout and drawing of the game screen into a grey picture. No InkView here: tested on a PC.
#ifndef VIEW_H
#define VIEW_H

#include <stdbool.h>
#include <stdint.h>

enum { GRID_W = 100, GRID_H = 34, MAP_X = 21, MAP_Y = 3, MAP_W = 79, MAP_H = 29 };

typedef enum { KIND_EMPTY, KIND_WALL, KIND_FLOOR, KIND_LIQUID, KIND_FIRE, KIND_CHASM, KIND_TRAP, KIND_TERRAIN, KIND_ITEM, KIND_CREATURE, KIND_PLAYER } CellKind;

typedef struct {
    uint32_t ch;            // Unicode
    uint8_t fore[3], back[3];  // 0-100
    uint8_t kind;           // CellKind
    bool deadly;            // lava, seen or remembered
    bool gas;               // a cloud over the cell
    bool window;            // covered by a window of the game
    bool blank;             // a part of the window without text; `ch` is what shows through
} Cell;

typedef struct { int x, y, w, h; } Rect;

typedef struct {
    Cell cells[GRID_H][GRID_W];
    int playerX, playerY;   // map coordinates
    bool question;          // the game waits for a place on the map, not for the next move
    bool wholeMap;          // the whole level instead of the cut-out around the player
    char status[2][160];
} Screen;

enum { BUTTON_COLUMNS = 4 };
typedef enum { BUTTON_NONE = -1, BUTTON_EXPLORE, BUTTON_REST, BUTTON_SEARCH, BUTTON_STAIRS,
               BUTTON_PACK, BUTTON_THROW, BUTTON_MAP, BUTTON_MENU, BUTTON_COUNT } Button;

typedef struct {
    int width, height;
    Rect messages, map, status, buttons;
    Rect shown;             // the part of the grid drawn in `map`, in grid cells
    int cellW, cellH, originX, originY;
    bool window;            // `shown` is a window of the game
    bool question;          // a place on the map is chosen; the bar cancels it
    bool more;              // the game waits until its message is read; any touch confirms it
} Layout;

typedef enum { TAP_NOTHING, TAP_CELL, TAP_BUTTON, TAP_OUTSIDE } TapKind;
typedef struct { TapKind kind; int x, y; Button button; } Tap;

// Bounding box of the window over the map; false when there is none.
bool windowBounds(const Screen *s, Rect *out);
void layoutScreen(const Screen *s, int width, int height, Layout *out);
Tap tapAt(const Layout *l, int px, int py);
uint8_t paperShade(const uint8_t back[3]);
// Message text of the three top rows, joined; at most `size` bytes of UTF-8.
void messageText(const Screen *s, char *out, int size);
// Smallest rectangle with all differences; false when the pictures are equal.
bool changedArea(const uint8_t *a, const uint8_t *b, int width, int height, Rect *out);

bool loadFonts(const char *directory);
void drawScreen(const Screen *s, const Layout *l, uint8_t *pixels);

#endif
