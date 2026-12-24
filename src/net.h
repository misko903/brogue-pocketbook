// Downloads over HTTPS (libcurl).
#ifndef BP_NET_H
#define BP_NET_H

#include <stdbool.h>

// Into memory (free it) or into a file. On failure NULL or false, with the reason in `error`.
char *netText(const char *url, const char *certificates, char *error, int errorSize);
bool netFile(const char *url, const char *path, const char *certificates, char *error, int errorSize);

#endif
