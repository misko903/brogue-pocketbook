// Runs Brogue in its own thread. The other side (InkView or a test) shows the pictures and sends touches.
#ifndef BP_PLATFORM_H
#define BP_PLATFORM_H

#include <stdbool.h>
#include <stdint.h>

#include "view.h"

typedef struct {
    int width, height;
    const char *assets;     // fonts
    const char *saves;      // the game writes its files here
    const char *openFile;   // a saved game to open; NULL = the newest one, or a new game
    uint64_t seed;          // of a new game; 0 = random
    void (*log)(const char *line);
} GameOptions;

typedef enum { INPUT_TAP, INPUT_HOLD, INPUT_TOGGLE_MAP, INPUT_ESCAPE } InputKind;

bool gameStart(const GameOptions *options);  // false: a file is missing
void gameInput(InputKind kind, int px, int py);
void gameKey(long key);       // a key of Brogue; used by the tests
bool gameWaiting(void);      // the game has handled all input and waits for more
bool gameFinished(void);     // the player has quit the game
// Copies the newest picture when it differs from the one taken last; `changed` is the area to redraw.
bool gameTakeFrame(uint8_t *pixels, Rect *changed, bool *newLevel);
bool gameStop(int timeoutMs);  // saves the game; false when it did not end in time

#endif
