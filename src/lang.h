// Translation of the texts of the game at the moment they are shown; the engine itself stays English.
// A language is one file, assets/lang/<code>.lang; its format is described in docs/translating.md.
// Not .txt: the reader would show the dictionaries among the books.
#ifndef BP_LANG_H
#define BP_LANG_H

#include <stdbool.h>

// Loads <directory>/<code>.lang; "en" or a missing file leaves the English texts. False: no such file.
bool langLoad(const char *directory, const char *code);
const char *langCode(void);
typedef struct { char code[16], name[48]; } Language;
// The languages in the directory with their own names, English included, sorted by the code; returns their number.
int langList(const char *directory, Language *out, int most);
const char *langName(void);
void langCapital(char *utf8);  // turns the first letter into a capital one, if it has one
// The text in the chosen language, or the same pointer when there is no translation. Colour escapes of the
// engine may be anywhere in it. The result is valid until the next few calls.
const char *tr(const char *english);
// Texts that were asked for and have no translation go to `report` (for the tests).
void langReportMissing(void (*report)(const char *english));

#endif
