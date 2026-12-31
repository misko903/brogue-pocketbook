// A new version of the application: which one there is, its check and its installation. No network and no
// InkView here: tested on a PC.
#ifndef BP_UPDATE_H
#define BP_UPDATE_H

#include <stdbool.h>

#define UPDATE_API "https://api.github.com/repos/misko903/brogue-pocketbook/releases?per_page=10"

typedef struct { char version[32], url[512], sha256[65]; } Release;

// Like 0.10.2; a missing number is 0. Negative when a is older than b.
int compareVersions(const char *a, const char *b);
// The newest release with a package in the answer of UPDATE_API; false: none, or not such an answer.
bool newestRelease(const char *json, Release *out);
bool sha256File(const char *path, char out[65]);
// Unpacks the package over the application: nothing is replaced until every file is unpacked. `root` is the
// memory of the reader. The previous programs stay as *.old until confirmUpdate; if the new one does not start,
// assets/brogue.app returns the old ones.
bool installPackage(const char *zip, const char *root, char *error, int errorSize);
void confirmUpdate(const char *directory);
// Up to 0.3.11 the dictionaries and licenses were *.txt and the reader showed them among the books. Removes those files;
// a dictionary the player added is renamed to *.lang. Only after confirmUpdate: the previous program needs them.
void removeFalseBooks(const char *directory);

#endif
