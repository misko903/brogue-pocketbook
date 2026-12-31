// Versions, the answer of GitHub, SHA-256, installation and return of the old program.
#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#include "../third_party/miniz/miniz.h"
#include "update.h"

#define CHECK(x) do { if (!(x)) { printf("FAIL line %d: %s\n", __LINE__, #x); return 1; } } while (0)
#define SHA "3bc71057459c30c6f035af88dc9c34a86db2a1aac3265d5195f0678078a12501"
#define ASSET(v) "{\"name\":\"brogue-pocketbook.zip\",\"digest\":\"sha256:" SHA "\",\"browser_download_url\":\"https://github.com/misko903/brogue-pocketbook/releases/download/v" v "/brogue-pocketbook.zip\"}"

static char root[] = "/tmp/bp-update-XXXXXX";

static const char *in(const char *name) {
    static char path[4][300];
    static int i;
    i = (i + 1) % 4;
    snprintf(path[i], sizeof path[i], "%s/%s", root, name);
    return path[i];
}

static void put(const char *name, const char *s) { FILE *f = fopen(in(name), "wb"); if (f) { fputs(s, f); fclose(f); } }

static bool has(const char *name, const char *s) {
    char b[100] = "";
    FILE *f = fopen(in(name), "rb");
    if (!f) return !s;
    b[fread(b, 1, sizeof b - 1, f)] = 0;
    fclose(f);
    return s && !strcmp(b, s);
}

static void pack(const char *extra, const char *program) {
    remove(in("p.zip"));
    if (program) mz_zip_add_mem_to_archive_file_in_place(in("p.zip"), "applications/brogue/brogue", program, strlen(program), NULL, 0, 6);
    mz_zip_add_mem_to_archive_file_in_place(in("p.zip"), extra, "text", 4, NULL, 0, 6);
}

int main(void) {
    CHECK(compareVersions("0.2.0", "0.10.0") < 0 && compareVersions("1.0", "1.0.0") == 0 && compareVersions("0.2.1", "0.2.0") > 0);
    CHECK(compareVersions("0.1.0", "dev-1234567") > 0);

    Release r;
    CHECK(newestRelease("[{\"tag_name\":\"v0.2.0\",\"assets\":[" ASSET("0.2.0") "]},{\"tag_name\":\"v0.10.0\",\"prerelease\":true,\"assets\":["
                        ASSET("0.10.0") "]},{\"tag_name\":\"v0.11.0\",\"assets\":[]},{\"tag_name\":\"v1.0\",\"draft\":true,\"assets\":[" ASSET("1.0") "]}]", &r));
    CHECK(!strcmp(r.version, "0.10.0") && strstr(r.url, "v0.10.0/") && !strcmp(r.sha256, SHA));
    CHECK(!newestRelease("[]", &r) && !newestRelease("<html>", &r) && !newestRelease("{\"message\":\"limit\"}", &r));
    CHECK(!newestRelease("[{\"tag_name\":\"v2\",\"assets\":[{\"name\":\"brogue-pocketbook.zip\",\"digest\":\"sha256:" SHA
                         "\",\"browser_download_url\":\"https://example.com/brogue-pocketbook.zip\"}]}]", &r));

    CHECK(mkdtemp(root));
    char sha[65], error[200];
    put("a", "abc");
    CHECK(sha256File(in("a"), sha) && !strcmp(sha, "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad"));
    put("a", "abcdbcdecdefdefgefghfghighijhijkijkljklmklmnlmnomnopnopq");
    CHECK(sha256File(in("a"), sha) && !strcmp(sha, "248d6a61d20638b8e5c026930c3e6039a33ce45964ff2167f6ecedd419db06c1"));

    mkdir(in("applications"), 0755);
    mkdir(in("applications/brogue"), 0755);
    put("applications/brogue/brogue", "one");
    pack("applications/brogue/lang/xx.txt", "two");
    CHECK(installPackage(in("p.zip"), root, error, sizeof error));
    CHECK(has("applications/brogue/brogue", "two") && has("applications/brogue/brogue.old", "one"));
    CHECK(has("applications/brogue/lang/xx.txt", "text") && has("applications/brogue/lang/xx.txt.new", NULL));
    CHECK(has("applications/brogue/update.pending", ""));
    confirmUpdate(in("applications/brogue"));
    CHECK(has("applications/brogue/brogue.old", NULL) && has("applications/brogue/update.pending", NULL));

    // refused packages change nothing
    pack("applications/../system/x", "three");
    CHECK(!installPackage(in("p.zip"), root, error, sizeof error) && has("applications/brogue/brogue", "two") && has("applications/brogue/brogue.new", NULL));
    pack("applications/brogue/readme", NULL);
    CHECK(!installPackage(in("p.zip"), root, error, sizeof error) && has("applications/brogue/readme", NULL) && has("applications/brogue/brogue", "two"));
    put("p.zip", "no zip");
    CHECK(!installPackage(in("p.zip"), root, error, sizeof error) && has("applications/brogue/brogue", "two"));

    // the launcher: the first start of a new program is let through, a second one without a confirmation is not
    char command[1000];
    pack("applications/brogue/readme", "exit 1\n");
    CHECK(installPackage(in("p.zip"), root, error, sizeof error));
    snprintf(command, sizeof command, "sed 's|^D=.*|D=%s/applications/brogue|; s|^exec.*|exit 0|' brogue.app > %s/run && sh %s/run", root, root, root);
    CHECK(!system(command) && has("applications/brogue/brogue", "exit 1\n") && has("applications/brogue/update.tried", ""));
    CHECK(!system(command) && has("applications/brogue/brogue", "two") && has("applications/brogue/brogue.old", NULL));
    CHECK(has("applications/brogue/update.pending", NULL) && has("applications/brogue/update.tried", NULL));

    // from one program (up to 0.3.4) to a script with two programs, and between two such packages
    pack("applications/brogue/brogue-allwinner", "script 1");
    CHECK(installPackage(in("p.zip"), root, error, sizeof error));
    CHECK(has("applications/brogue/brogue.old", "two") && has("applications/brogue/brogue-allwinner", "text") && has("applications/brogue/brogue-allwinner.old", NULL));
    confirmUpdate(in("applications/brogue"));
    put("applications/brogue/brogue-allwinner", "allwinner 1");
    put("applications/brogue/brogue-rk3566", "rk3566 1");
    pack("applications/brogue/brogue-allwinner", "script 2");
    mz_zip_add_mem_to_archive_file_in_place(in("p.zip"), "applications/brogue/brogue-rk3566", "text", 4, NULL, 0, 6);
    CHECK(installPackage(in("p.zip"), root, error, sizeof error));
    CHECK(has("applications/brogue/brogue", "script 2") && has("applications/brogue/brogue-rk3566", "text") && has("applications/brogue/brogue-rk3566.old", "rk3566 1"));
    snprintf(command, sizeof command, "sh %s/run && sh %s/run", root, root);
    CHECK(!system(command));  // not confirmed: all three return
    CHECK(has("applications/brogue/brogue", "script 1") && has("applications/brogue/brogue-allwinner", "allwinner 1") && has("applications/brogue/brogue-rk3566", "rk3566 1"));
    CHECK(has("applications/brogue/brogue.old", NULL) && has("applications/brogue/brogue-allwinner.old", NULL) && has("applications/brogue/update.pending", NULL));
    CHECK(installPackage(in("p.zip"), root, error, sizeof error));
    remove(in("applications/brogue/brogue-rk3566"));  // the power went off in the middle
    snprintf(command, sizeof command, "sh %s/run", root);
    CHECK(!system(command) && has("applications/brogue/brogue", "script 1") && has("applications/brogue/brogue-rk3566", "rk3566 1"));
    CHECK(installPackage(in("p.zip"), root, error, sizeof error));
    confirmUpdate(in("applications/brogue"));
    CHECK(has("applications/brogue/brogue-allwinner.old", NULL) && has("applications/brogue/brogue-rk3566.old", NULL) && !system(command) && has("applications/brogue/brogue", "script 2"));

    // nothing in the application looks like a book
    static const char *const old[] = {"DejaVu-LICENSE.txt", "ICON-LICENSE.txt", "update.zip", "lang/sk.txt", "lang/yy.txt"};
    char name[100];
    for (int i = 0; i < 5; i++) {
        snprintf(name, sizeof name, "applications/brogue/%s", old[i]);
        put(name, "old");
    }
    put("applications/brogue/lang/sk.lang", "new");
    removeFalseBooks(in("applications/brogue"));
    for (int i = 0; i < 5; i++) {
        snprintf(name, sizeof name, "applications/brogue/%s", old[i]);
        CHECK(has(name, NULL));
    }
    CHECK(has("applications/brogue/lang/sk.lang", "new") && has("applications/brogue/lang/yy.lang", "old"));

    // the choice of the program: assets/brogue.sh
    put("applications/brogue/brogue-allwinner", "#!/bin/sh\necho allwinner\n");
    put("applications/brogue/brogue-rk3566", "#!/bin/sh\n[ \"$1\" = --check ] || echo rk3566\n");
    static const char *const cases[][2] = {{"a", "rk3566\n"}, {"nothing", "allwinner\n"}};
    for (int i = 0; i < 3; i++) {
        if (i == 2) put("applications/brogue/brogue-rk3566", "#!/bin/sh\nexit 127\n");  // its libraries are missing
        snprintf(command, sizeof command, "chmod 755 %s/applications/brogue/brogue-*; sed 's|^D=.*|D=%s/applications/brogue|; s|/lib/ld-linux-armhf.so.3|%s/%s|' brogue.sh > %s/choose && sh %s/choose > %s/chosen",
                 root, root, root, cases[i % 2][0], root, root, root);
        CHECK(!system(command) && has("chosen", i == 2 ? "allwinner\n" : cases[i][1]));
    }
    snprintf(command, sizeof command, "rm -r %s", root);
    CHECK(!system(command));
    puts("update: ok");
    return 0;
}
