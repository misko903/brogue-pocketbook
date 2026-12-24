#define _GNU_SOURCE
#include "net.h"

#include <curl/curl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { MAX_TEXT = 1024 * 1024 };
typedef struct { char *data; size_t size; } Buffer;

static size_t toMemory(char *p, size_t size, size_t n, void *user) {
    Buffer *b = user;
    n *= size;
    char *more = b->size + n < MAX_TEXT ? realloc(b->data, b->size + n + 1) : NULL;
    if (!more) return 0;
    b->data = more;
    memcpy(b->data + b->size, p, n);
    b->size += n;
    b->data[b->size] = 0;
    return n;
}

static bool fetch(const char *url, const char *certificates, FILE *file, Buffer *buffer, char *error, int errorSize) {
    static bool ready;
    if (!ready) ready = curl_global_init(CURL_GLOBAL_DEFAULT) == 0;
    CURL *c = curl_easy_init();
    if (!c) { snprintf(error, (size_t)errorSize, "curl"); return false; }
    curl_easy_setopt(c, CURLOPT_URL, url);
    curl_easy_setopt(c, CURLOPT_USERAGENT, "brogue-pocketbook");
    curl_easy_setopt(c, CURLOPT_CAINFO, certificates);
    curl_easy_setopt(c, CURLOPT_FOLLOWLOCATION, 1L);
    curl_easy_setopt(c, CURLOPT_MAXREDIRS, 5L);
    curl_easy_setopt(c, CURLOPT_PROTOCOLS, (long)CURLPROTO_HTTPS);
    curl_easy_setopt(c, CURLOPT_REDIR_PROTOCOLS, (long)CURLPROTO_HTTPS);
    curl_easy_setopt(c, CURLOPT_CONNECTTIMEOUT, 15L);
    curl_easy_setopt(c, CURLOPT_TIMEOUT, 120L);
    curl_easy_setopt(c, CURLOPT_NOSIGNAL, 1L);
    curl_easy_setopt(c, CURLOPT_FAILONERROR, 1L);
    if (file) curl_easy_setopt(c, CURLOPT_WRITEDATA, file);
    else {
        curl_easy_setopt(c, CURLOPT_WRITEFUNCTION, toMemory);
        curl_easy_setopt(c, CURLOPT_WRITEDATA, buffer);
    }
    const CURLcode rc = curl_easy_perform(c);
    long status = 0;
    curl_easy_getinfo(c, CURLINFO_RESPONSE_CODE, &status);
    if (rc != CURLE_OK) snprintf(error, (size_t)errorSize, "%s (%d, HTTP %ld)", curl_easy_strerror(rc), (int)rc, status);
    curl_easy_cleanup(c);
    return rc == CURLE_OK;
}

char *netText(const char *url, const char *certificates, char *error, int errorSize) {
    Buffer b = {NULL, 0};
    if (fetch(url, certificates, NULL, &b, error, errorSize) && b.data) return b.data;
    free(b.data);
    return NULL;
}

bool netFile(const char *url, const char *path, const char *certificates, char *error, int errorSize) {
    FILE *f = fopen(path, "wb");
    if (!f) { snprintf(error, (size_t)errorSize, "%s", path); return false; }
    bool ok = fetch(url, certificates, f, NULL, error, errorSize);
    if (fclose(f) && ok) { snprintf(error, (size_t)errorSize, "%s", path); ok = false; }
    if (!ok) remove(path);
    return ok;
}
