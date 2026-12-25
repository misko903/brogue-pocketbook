// The entry of the game in the menu of the reader (its file view.json). No InkView here: tested on a PC.
#ifndef BP_MENU_H
#define BP_MENU_H

#include <stdbool.h>

// Gives the entry of the game its icon and takes out the one of brogue-test, which was in the packages up to 0.3.0.
// The changed text (to be freed), or NULL when all is in place or the file does not have the expected shape; it must
// then stay as it is.
// With `move` the game goes from the general applications among the games; `hasGames` tells if there is such a group.
char *menuWithGame(const char *viewJson, bool move, bool *hasGames);
// The same for the file; the text before the first change stays as <path>.brogue.bak. False when it was not changed.
// The move is made only once, then the file `movedMark` exists: a player may want the game elsewhere.
bool fixMenu(const char *path, const char *movedMark);

#endif
