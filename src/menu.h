// The entry of the game in the menu of the reader (its file view.json). No InkView here: tested on a PC.
#ifndef BP_MENU_H
#define BP_MENU_H

#include <stdbool.h>

// Gives the entry of the game its icon and takes out the one of brogue-test, which was in the packages up to 0.3.0.
// The changed text (to be freed), or NULL when all is in place or the file does not have the expected shape; it must
// then stay as it is.
char *menuWithGame(const char *viewJson);
// The same for the file; the text before the first change stays as <path>.brogue.bak. False when it was not changed.
bool fixMenu(const char *path);

#endif
