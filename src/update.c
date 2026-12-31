#define _GNU_SOURCE
#include "update.h"

#include <dirent.h>
#include <errno.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#include "cJSON.h"
#include "../third_party/miniz/miniz.h"

#define PACKAGE   "brogue-pocketbook.zip"
#define PROGRAM   "applications/brogue/brogue"
#define TOP       "applications/"
#define HOST      "https://github.com/misko903/brogue-pocketbook/"

// PROGRAM is a script that starts one of the others, see assets/brogue.sh; up to 0.3.4 it was the program itself.
static const char *const PROGRAMS[] = {PROGRAM, PROGRAM "-allwinner", PROGRAM "-rk3566"};
enum { PROGRAM_COUNT = sizeof PROGRAMS / sizeof *PROGRAMS };
enum { PATH_SIZE = 512, MAX_FILES = 200, MAX_BYTES = 64 * 1024 * 1024 };

int compareVersions(const char *a, const char *b) {
    for (int i = 0; i < 3; i++) {
        char *endA, *endB;
        const long x = strtol(a, &endA, 10), y = strtol(b, &endB, 10);
        if (x != y) return x < y ? -1 : 1;
        a = *endA == '.' ? endA + 1 : "";
        b = *endB == '.' ? endB + 1 : "";
    }
    return 0;
}

static const char *text(const cJSON *o, const char *name) {
    const char *s = cJSON_GetStringValue(cJSON_GetObjectItemCaseSensitive(o, name));
    return s ? s : "";
}

bool newestRelease(const char *json, Release *out) {
    cJSON *all = cJSON_Parse(json);
    bool found = false;
    const cJSON *r, *a;
    cJSON_ArrayForEach(r, all) {
        const char *tag = text(r, "tag_name");
        if (*tag == 'v') tag++;
        if (*tag < '0' || *tag > '9' || strlen(tag) >= sizeof out->version || cJSON_IsTrue(cJSON_GetObjectItemCaseSensitive(r, "draft"))) continue;
        if (found && compareVersions(tag, out->version) <= 0) continue;
        cJSON_ArrayForEach(a, cJSON_GetObjectItemCaseSensitive(r, "assets")) {
            const char *url = text(a, "browser_download_url"), *digest = text(a, "digest");
            // without a digest the download could not be checked
            if (strcmp(text(a, "name"), PACKAGE) || strncmp(url, HOST, strlen(HOST)) || strlen(url) >= sizeof out->url ||
                strncmp(digest, "sha256:", 7) || strlen(digest) != 7 + 64) continue;
            strcpy(out->version, tag);
            strcpy(out->url, url);
            strcpy(out->sha256, digest + 7);
            found = true;
        }
    }
    cJSON_Delete(all);
    return found;
}

// --- SHA-256 ----------------------------------------------------------------------------------

static uint32_t rotr(uint32_t x, int n) { return x >> n | x << (32 - n); }

static void shaBlock(uint32_t h[8], const uint8_t *p) {
    static const uint32_t K[64] = {
        0x428a2f98, 0x71374491, 0xb5c0fbcf, 0xe9b5dba5, 0x3956c25b, 0x59f111f1, 0x923f82a4, 0xab1c5ed5,
        0xd807aa98, 0x12835b01, 0x243185be, 0x550c7dc3, 0x72be5d74, 0x80deb1fe, 0x9bdc06a7, 0xc19bf174,
        0xe49b69c1, 0xefbe4786, 0x0fc19dc6, 0x240ca1cc, 0x2de92c6f, 0x4a7484aa, 0x5cb0a9dc, 0x76f988da,
        0x983e5152, 0xa831c66d, 0xb00327c8, 0xbf597fc7, 0xc6e00bf3, 0xd5a79147, 0x06ca6351, 0x14292967,
        0x27b70a85, 0x2e1b2138, 0x4d2c6dfc, 0x53380d13, 0x650a7354, 0x766a0abb, 0x81c2c92e, 0x92722c85,
        0xa2bfe8a1, 0xa81a664b, 0xc24b8b70, 0xc76c51a3, 0xd192e819, 0xd6990624, 0xf40e3585, 0x106aa070,
        0x19a4c116, 0x1e376c08, 0x2748774c, 0x34b0bcb5, 0x391c0cb3, 0x4ed8aa4a, 0x5b9cca4f, 0x682e6ff3,
        0x748f82ee, 0x78a5636f, 0x84c87814, 0x8cc70208, 0x90befffa, 0xa4506ceb, 0xbef9a3f7, 0xc67178f2};
    uint32_t w[64], v[8];
    for (int i = 0; i < 16; i++) w[i] = (uint32_t)p[4 * i] << 24 | (uint32_t)p[4 * i + 1] << 16 | (uint32_t)p[4 * i + 2] << 8 | p[4 * i + 3];
    for (int i = 16; i < 64; i++) {
        const uint32_t s0 = rotr(w[i - 15], 7) ^ rotr(w[i - 15], 18) ^ w[i - 15] >> 3;
        const uint32_t s1 = rotr(w[i - 2], 17) ^ rotr(w[i - 2], 19) ^ w[i - 2] >> 10;
        w[i] = w[i - 16] + s0 + w[i - 7] + s1;
    }
    memcpy(v, h, sizeof v);
    for (int i = 0; i < 64; i++) {
        const uint32_t s1 = rotr(v[4], 6) ^ rotr(v[4], 11) ^ rotr(v[4], 25);
        const uint32_t t1 = v[7] + s1 + ((v[4] & v[5]) ^ (~v[4] & v[6])) + K[i] + w[i];
        const uint32_t s0 = rotr(v[0], 2) ^ rotr(v[0], 13) ^ rotr(v[0], 22);
        const uint32_t t2 = s0 + ((v[0] & v[1]) ^ (v[0] & v[2]) ^ (v[1] & v[2]));
        memmove(v + 1, v, 7 * sizeof *v);
        v[4] += t1;
        v[0] = t1 + t2;
    }
    for (int i = 0; i < 8; i++) h[i] += v[i];
}

bool sha256File(const char *path, char out[65]) {
    FILE *f = fopen(path, "rb");
    if (!f) return false;
    uint32_t h[8] = {0x6a09e667, 0xbb67ae85, 0x3c6ef372, 0xa54ff53a, 0x510e527f, 0x9b05688c, 0x1f83d9ab, 0x5be0cd19};
    uint8_t b[128];
    uint64_t total = 0;
    size_t n;
    while ((n = fread(b, 1, 64, f)) == 64) { shaBlock(h, b); total += 64; }
    const bool ok = !ferror(f);
    fclose(f);
    total = (total + n) * 8;
    memset(b + n, 0, sizeof b - n);
    b[n] = 0x80;
    const size_t end = n < 56 ? 64 : 128;
    for (int i = 0; i < 8; i++) b[end - 1 - i] = (uint8_t)(total >> (8 * i));
    shaBlock(h, b);
    if (end == 128) shaBlock(h, b + 64);
    for (int i = 0; i < 8; i++) sprintf(out + 8 * i, "%08x", (unsigned)h[i]);
    return ok;
}

// --- installation -----------------------------------------------------------------------------

static void makeParents(char *path) {
    for (char *s = strchr(path + 1, '/'); s; s = strchr(s + 1, '/')) {
        *s = 0;
        mkdir(path, 0755);
        *s = '/';
    }
}

static bool goodName(const char *name) {
    return !strncmp(name, TOP, strlen(TOP)) && !strstr(name, "..") && !strchr(name, '\\');
}

static bool writeFile(const char *path, const void *data, size_t size) {
    FILE *f = fopen(path, "wb");
    if (!f) return false;
    bool ok = fwrite(data, 1, size, f) == size;
    ok = !fflush(f) && !fsync(fileno(f)) && ok;
    if (fclose(f)) ok = false;
    if (ok) chmod(path, 0755);
    return ok;
}

static void programPath(char path[PATH_SIZE], const char *root, int i, const char *ending) {
    snprintf(path, PATH_SIZE, "%s/%s%s", root, PROGRAMS[i], ending);
}

// The previous programs, if there are any, stand in for the new ones again.
static void returnPrograms(const char *root) {
    char path[PATH_SIZE], old[PATH_SIZE];
    for (int i = PROGRAM_COUNT - 1; i >= 0; i--) {
        programPath(path, root, i, "");
        programPath(old, root, i, ".old");
        if (!access(old, F_OK)) rename(old, path);
    }
}

static bool keepPrograms(const char *root) {
    char path[PATH_SIZE], old[PATH_SIZE];
    for (int i = 0; i < PROGRAM_COUNT; i++) {  // those of an update long ago must not come back
        programPath(old, root, i, ".old");
        remove(old);
    }
    for (int i = 0; i < PROGRAM_COUNT; i++) {
        programPath(path, root, i, "");
        programPath(old, root, i, ".old");
        if (!access(path, F_OK) && rename(path, old)) return false;
    }
    return true;
}

bool installPackage(const char *path, const char *root, char *error, int errorSize) {
    char target[PATH_SIZE], fresh[PATH_SIZE + 8];
    static char names[MAX_FILES][256];
    int count = 0;
    bool ok = true, program = false;
    mz_zip_archive zip;
    memset(&zip, 0, sizeof zip);
    if (!mz_zip_reader_init_file(&zip, path, 0)) {
        snprintf(error, (size_t)errorSize, "the package cannot be read");
        return false;
    }
    mz_uint64 bytes = 0;
    const int files = (int)mz_zip_reader_get_num_files(&zip);
    for (int i = 0; ok && i < files; i++) {
        mz_zip_archive_file_stat st;
        if (!mz_zip_reader_file_stat(&zip, (mz_uint)i, &st) || !goodName(st.m_filename) || strlen(st.m_filename) >= sizeof names[0] ||
            count == MAX_FILES || (bytes += st.m_uncomp_size) > MAX_BYTES) {
            snprintf(error, (size_t)errorSize, "the package has an unexpected content");
            ok = false;
            break;
        }
        if (st.m_is_directory) continue;
        snprintf(target, sizeof target, "%s/%s", root, st.m_filename);
        makeParents(target);
        snprintf(fresh, sizeof fresh, "%s.new", target);
        size_t size = 0;
        void *data = mz_zip_reader_extract_to_heap(&zip, (mz_uint)i, &size, 0);
        strcpy(names[count++], st.m_filename);
        ok = (data || !st.m_uncomp_size) && writeFile(fresh, data, size);
        if (!ok) snprintf(error, (size_t)errorSize, "%s: %s", st.m_filename, data ? strerror(errno) : "damaged");
        mz_free(data);
        if (!strcmp(st.m_filename, PROGRAM)) program = true;
    }
    mz_zip_reader_end(&zip);
    if (ok && !program) {
        snprintf(error, (size_t)errorSize, "the package has no program");
        ok = false;
    }
    char pending[PATH_SIZE];
    snprintf(pending, sizeof pending, "%s/applications/brogue/update.pending", root);
    if (ok && (!keepPrograms(root) || !writeFile(pending, "", 0))) {
        snprintf(error, (size_t)errorSize, "%s", strerror(errno));
        returnPrograms(root);
        ok = false;
    }
    // from here on the launcher returns the old programs when anything goes wrong
    for (int i = 0; i < count; i++) {
        snprintf(target, sizeof target, "%s/%.255s", root, names[i]);
        snprintf(fresh, sizeof fresh, "%s.new", target);
        if (!ok) remove(fresh);
        else if (rename(fresh, target)) {
            snprintf(error, (size_t)errorSize, "%s: %s", names[i], strerror(errno));
            ok = false;
            returnPrograms(root);
            remove(pending);
        }
    }
    sync();
    return ok;
}

void confirmUpdate(const char *directory) {
    static const char *const names[] = {"update.pending", "update.tried", "brogue.old", "brogue-allwinner.old",
                                        "brogue-rk3566.old"};  // in this order
    char path[PATH_SIZE];
    for (size_t i = 0; i < sizeof names / sizeof *names; i++) {
        snprintf(path, sizeof path, "%s/%s", directory, names[i]);
        remove(path);
    }
}

void removeFalseBooks(const char *directory) {
    static const char *const names[] = {"DejaVu-LICENSE.txt", "ICON-LICENSE.txt", "update.zip"};
    char path[PATH_SIZE], renamed[PATH_SIZE];
    for (size_t i = 0; i < sizeof names / sizeof *names; i++) {
        snprintf(path, sizeof path, "%s/%s", directory, names[i]);
        remove(path);
    }
    snprintf(path, sizeof path, "%s/lang", directory);
    DIR *d = opendir(path);
    for (struct dirent *e; d && (e = readdir(d));) {
        const size_t n = strcspn(e->d_name, ".");
        if (!n || n > 15 || strcmp(e->d_name + n, ".txt")) continue;
        snprintf(path, sizeof path, "%s/lang/%.*s.txt", directory, (int)n, e->d_name);
        snprintf(renamed, sizeof renamed, "%s/lang/%.*s.lang", directory, (int)n, e->d_name);
        if (!access(renamed, F_OK)) remove(path);
        else rename(path, renamed);
    }
    if (d) closedir(d);
}
