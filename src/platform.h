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
    const char *language;   // when the player has not chosen one yet; NULL = English
    bool updates;           // the menu offers to look for a new version
    bool guide;             // the first new game begins with the guide
    uint64_t seed;          // of a new game; 0 = random
    void (*log)(const char *line);
} GameOptions;

typedef enum { INPUT_TAP, INPUT_HOLD, INPUT_ESCAPE,
               INPUT_NEXT, INPUT_PREVIOUS, INPUT_MENU } InputKind;  // the keys of the reader

bool gameStart(const GameOptions *options);  // false: a file is missing
void gameInput(InputKind kind, int px, int py);
// The game wants a text: true with its question and the present entry. Answer with gameText.
bool gameAsksText(char *question, int questionSize, char *entry, int entrySize, int *maxLength, bool *numbersOnly);
bool gameWantsUpdate(void);  // the player has chosen it in the menu; true once
void gameText(const char *text);  // NULL = cancelled; only printable ASCII is passed on

// For the tests:
void gameKey(long key);                            // a key of Brogue
bool gameFind(const char *text, int *px, int *py);  // where the display shows a text of the game
bool gameInSync(void);
bool gameWaiting(void);      // the game has handled all input and waits for more
bool gameWaitDone(int ms);    // waits at most this long for gameWaiting()
long gameCpuMs(void);        // how long the processor has worked for the game
bool gameFinished(void);     // the player has quit the game
// Copies the newest picture when it differs from the one taken last; `changed` is the area to redraw.
bool gameTakeFrame(uint8_t *pixels, Rect *changed, bool *newLevel);
bool gameStop(int timeoutMs);  // saves the game; false when it did not end in time

#endif
