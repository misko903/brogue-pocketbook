// The game without a reader: plays a script and writes pictures of the display.
//   host --test ASSETS            self-test in a temporary directory
//   host ASSETS SAVES SCRIPT OUT  SCRIPT is a list of: x z s d(own) i T(hrow) m M(ap) e(scape) tX,Y hX,Y wN (N explores)
#define _GNU_SOURCE
#include <dirent.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
#include <sys/wait.h>

#include "lang.h"
#include "platform.h"

enum { W = 1072, H = 1448 };
static uint8_t pixels[W * H];

static void logLine(const char *s) { fprintf(stderr, "%s\n", s); }

static void missing(const char *s) { fprintf(stderr, "MISSING %s\n", s); }

static double now(void) {
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return t.tv_sec + t.tv_nsec / 1e9;
}

static bool settle(double limit) {
    const double end = now() + limit;
    while (!gameWaiting()) {
        if (now() > end) return false;
        usleep(500);
    }
    Rect r;
    bool level;
    gameTakeFrame(pixels, &r, &level);
    return true;
}

static void save(const char *dir, int n) {
    char path[PATH_MAX + 20];
    snprintf(path, sizeof path, "%s/%03d.pgm", dir, n);
    FILE *f = fopen(path, "wb");
    if (!f) return;
    fprintf(f, "P5 %d %d 255\n", W, H);
    fwrite(pixels, 1, sizeof pixels, f);
    fclose(f);
}

static void button(Button b) { gameInput(INPUT_TAP, W / 8 + b % BUTTON_COLUMNS * W / 4, H - H * 15 / 100 + 30 + b / BUTTON_COLUMNS * H * 75 / 1000); }

static bool start(const char *assets, const char *saves, uint64_t seed) {
    static char full[PATH_MAX];
    if (!realpath(assets, full)) return false;
    if (getenv("BP_MISSING")) langReportMissing(missing);
    const GameOptions o = {W, H, full, saves, NULL, getenv("BP_LANG"), true, getenv("BP_GUIDE") != NULL, seed, logLine};
    return gameStart(&o) && settle(60);
}

#define CHECK(x) do { if (!(x)) { save("/tmp", 998); printf("FAIL line %d: %s\n", __LINE__, #x); fflush(stdout); _exit(1); } } while (0)

static int saves(const char *dir) {
    int n = 0;
    DIR *d = opendir(dir);
    for (struct dirent *e; d && (e = readdir(d));) n += strstr(e->d_name, ".broguesave") != NULL;
    if (d) closedir(d);
    return n;
}

static int child(void (*part)(const char *, const char *), const char *assets, const char *dir) {
    fflush(stdout);
    const pid_t p = fork();
    if (!p) { part(assets, dir); _exit(0); }
    int status;
    waitpid(p, &status, 0);
    return WIFEXITED(status) ? WEXITSTATUS(status) : 99;
}

static uint8_t before[W * H];

static void playAndQuit(const char *assets, const char *dir) {
    CHECK(start(assets, dir, 12345));
    memcpy(before, pixels, sizeof before);
    for (int i = 0; i < 12; i++) { button(BUTTON_EXPLORE); CHECK(settle(20)); }
    CHECK(memcmp(before, pixels, sizeof before));
    gameInput(INPUT_TAP, 536, 20);     // beside the map: nothing happens
    gameInput(INPUT_TAP, 536, 700);
    CHECK(settle(20));
    button(BUTTON_PACK); CHECK(settle(20));
    gameInput(INPUT_ESCAPE, 0, 0); CHECK(settle(20));
    FILE *f = fopen("/tmp/bp-last.raw", "wb"); fwrite(pixels, 1, sizeof pixels, f); fclose(f);
    CHECK(gameStop(10000));
}

static void resumeAndCompare(const char *assets, const char *dir) {
    CHECK(start(assets, dir, 0));
    FILE *f = fopen("/tmp/bp-last.raw", "rb"); CHECK(f && fread(before, 1, sizeof before, f) == sizeof before); fclose(f);
    // the same map and status; the messages at the top are not part of a saved game
    const size_t skip = (size_t)W * (H / 10 + 5);
    if (memcmp(before + skip, pixels + skip, sizeof before - skip)) {
        f = fopen("/tmp/bp-now.raw", "wb"); fwrite(pixels, 1, sizeof pixels, f); fclose(f);
        CHECK(!"the resumed game looks different, see /tmp/bp-*.raw");
    }
    button(BUTTON_EXPLORE);
    CHECK(gameStop(10000));            // closed while walking
}

static void playAndCrash(const char *assets, const char *dir) {
    CHECK(start(assets, dir, 0));
    for (int i = 0; i < 15; i++) { button(BUTTON_SEARCH); CHECK(settle(20)); }
    _exit(0);
}

static void resumeOnly(const char *assets, const char *dir) {
    CHECK(start(assets, dir, 0));
    CHECK(gameStop(10000));
}

static bool screenLost;  // set from the log: the loaded game does not match its record
static void watchLog(const char *s) { if (strstr(s, "out of sync")) screenLost = true; logLine(s); }

// Opening the pack or a command and closing it again leaves no trace, also when the record is written in between.
static void cancelManyCommands(const char *assets, const char *dir) {
    CHECK(start(assets, dir, 777));
    for (int i = 0; i < 40; i++) {
        gameKey(i % 2 ? 'a' : 't'); CHECK(settle(20));
        gameInput(INPUT_ESCAPE, 0, 0); CHECK(settle(20));
        gameInput(INPUT_ESCAPE, 0, 0); CHECK(settle(20));
        if (i % 5 == 0) { button(BUTTON_EXPLORE); CHECK(settle(20)); }
    }
    gameKey('t'); CHECK(settle(20));   // closed in the middle of a question
    CHECK(gameStop(10000));
}

static void resumeInSync(const char *assets, const char *dir) {
    static char full[PATH_MAX];
    CHECK(realpath(assets, full));
    const GameOptions o = {W, H, full, dir, NULL, getenv("BP_LANG"), true, false, 0, watchLog};
    CHECK(gameStart(&o) && settle(60));
    for (int i = 0; i < 5; i++) { button(BUTTON_EXPLORE); CHECK(settle(20)); }
    CHECK(!screenLost && gameInSync());
    CHECK(gameStop(10000));
}

// Starving: the game asks for --MORE-- inside a turn. The reader may be closed right then.
static void closeInsideTurn(const char *assets, const char *dir) {
    CHECK(start(assets, dir, 6));
    gameKey('&'); settle(20); gameKey('y'); settle(20);
    for (int i = 0; i < 170; i++) {
        button(BUTTON_EXPLORE); settle(30);
        if (i % 4 == 3) { gameKey('Z'); settle(30); }
        if (i % 6 == 5) { gameKey('>'); settle(30); gameKey('>'); settle(30); }
        if (i % 40 == 39) { gameInput(INPUT_ESCAPE, 0, 0); settle(30); }
    }
    CHECK(gameStop(10000));
}

// --- a player who only touches what the display shows ---

static bool shown(const char *text) { int x, y; return gameFind(text, &x, &y); }

static bool touch(const char *text) {
    int x, y;
    if (!gameFind(text, &x, &y)) { printf("not on the display: %s\n", text); save("/tmp", 998); return false; }
    gameInput(INPUT_TAP, x, y);
    return settle(20);
}

static bool typeText(const char *text) {
    char question[160], entry[128];
    int most;
    bool numbers;
    if (!gameAsksText(question, sizeof question, entry, sizeof entry, &most, &numbers) || !question[0]) return false;
    gameText(text);
    return settle(20) && !gameAsksText(question, sizeof question, entry, sizeof entry, &most, &numbers);
}

static void confirmMessages(void) {  // --MORE-- is confirmed by a touch anywhere; on the map edge otherwise nothing happens
    for (int i = 0; i < 3; i++) { gameInput(INPUT_TAP, 536, 20); settle(20); }
}

static void useThings(const char *assets, const char *dir) {
    CHECK(start(assets, dir, 12345));
    // throw a dart from the bar, at a place on the map
    button(BUTTON_THROW); CHECK(settle(20)); CHECK(touch("darts"));
    CHECK(!shown("darts"));
    gameInput(INPUT_TAP, 536, 700); CHECK(settle(20)); confirmMessages();
    button(BUTTON_PACK); CHECK(settle(20)); CHECK(shown("14 +0 darts"));
    // the same from the pack, but cancelled
    CHECK(touch("darts")); CHECK(touch(" throw ")); gameInput(INPUT_ESCAPE, 0, 0); CHECK(settle(20)); confirmMessages();
    button(BUTTON_PACK); CHECK(settle(20)); CHECK(shown("14 +0 darts"));
    // take the armor off
    CHECK(touch("leather armor")); CHECK(touch(" remove ")); confirmMessages();
    button(BUTTON_PACK); CHECK(settle(20)); CHECK(!shown("(worn)"));
    gameInput(INPUT_ESCAPE, 0, 0); CHECK(settle(20));
    // find a scroll, name it, read it
    for (int i = 0; i < 25; i++) {
        button(BUTTON_PACK); CHECK(settle(20));
        const bool have = shown("scroll");
        gameInput(INPUT_ESCAPE, 0, 0); CHECK(settle(20));
        if (have) break;
        button(BUTTON_EXPLORE); CHECK(settle(20)); confirmMessages();
    }
    button(BUTTON_PACK); CHECK(settle(20)); CHECK(touch("scroll")); CHECK(touch(" call "));
    CHECK(typeText("mo\xC5\xBE" "no mapa")); confirmMessages();   // letters the game does not have are left out
    button(BUTTON_PACK); CHECK(settle(20)); CHECK(shown("mono mapa"));
    CHECK(touch("mono mapa")); CHECK(touch(" call ")); CHECK(typeText(NULL)); confirmMessages();  // cancelled: keeps the name
    button(BUTTON_PACK); CHECK(settle(20)); CHECK(touch("mono mapa")); CHECK(touch(" apply "));
    for (int i = 0; i < 4; i++) { gameInput(INPUT_ESCAPE, 0, 0); CHECK(settle(20)); }
    button(BUTTON_PACK); CHECK(settle(20)); CHECK(!shown("mono mapa"));
    gameInput(INPUT_ESCAPE, 0, 0); CHECK(settle(20));
    CHECK(gameStop(10000));
}

static void saveFromMenu(const char *assets, const char *dir) {
    CHECK(start(assets, dir, 5));
    button(BUTTON_EXPLORE); CHECK(settle(20));
    button(BUTTON_MENU); CHECK(settle(20)); CHECK(touch("Save and exit")); CHECK(touch(" Yes "));
    CHECK(gameFinished());             // no message to confirm: the application closes by itself
    CHECK(saves(dir) == 1);
    CHECK(gameStop(10000));
    CHECK(saves(dir) == 1);
}

// Back on the title screen the game must wait for a touch and not animate without end.
static void quitToTitle(const char *assets, const char *dir) {
    CHECK(start(assets, dir, 5));
    button(BUTTON_MENU); CHECK(settle(20)); CHECK(touch("Quit and abandon")); CHECK(touch("Yes"));
    for (int i = 0; i < 10 && !shown("New Game"); i++) { gameInput(INPUT_TAP, 536, 700); CHECK(settle(20)); }
    CHECK(touch("Quit")); CHECK(gameFinished());
    CHECK(gameStop(10000));
}

static bool key(InputKind kind) {
    gameInput(kind, 0, 0);
    return settle(20);
}

// The keys of the reader: they turn pages in windows; on the map they explore and show the whole level.
static void keys(const char *assets, const char *dir) {
    CHECK(start(assets, dir, 5));
    CHECK(key(INPUT_MENU)); CHECK(shown("Save and exit")); CHECK(key(INPUT_MENU)); CHECK(!shown("Save and exit"));
    CHECK(key(INPUT_MENU)); CHECK(touch("How to play")); CHECK(key(INPUT_NEXT)); CHECK(shown("potion"));
    CHECK(key(INPUT_NEXT)); CHECK(shown("deadly lava")); CHECK(key(INPUT_NEXT)); CHECK(shown("goblin"));
    CHECK(key(INPUT_PREVIOUS)); CHECK(shown("deadly lava")); CHECK(key(INPUT_PREVIOUS)); CHECK(key(INPUT_PREVIOUS)); CHECK(shown("dragon"));
    CHECK(key(INPUT_ESCAPE)); CHECK(!shown("dragon"));
    button(BUTTON_PACK); CHECK(settle(20)); CHECK(key(INPUT_NEXT)); CHECK(shown(" drop "));   // the first item, then the second
    static uint8_t before[W * H];
    memcpy(before, pixels, sizeof before);
    CHECK(key(INPUT_NEXT)); CHECK(shown(" drop ")); CHECK(memcmp(before, pixels, sizeof before));
    CHECK(key(INPUT_PREVIOUS)); CHECK(!memcmp(before, pixels, sizeof before));
    CHECK(key(INPUT_ESCAPE)); CHECK(key(INPUT_ESCAPE)); CHECK(!shown(" drop "));
    memcpy(before, pixels, sizeof before);
    CHECK(key(INPUT_PREVIOUS)); CHECK(memcmp(before, pixels, sizeof before));  // the whole level
    CHECK(key(INPUT_PREVIOUS)); CHECK(!memcmp(before, pixels, sizeof before)); // and back
    CHECK(key(INPUT_NEXT)); CHECK(memcmp(before, pixels, sizeof before));      // explores
    CHECK(gameStop(10000)); CHECK(saves(dir) == 1);
}

static bool chooseLanguage(const char *label, const char *name) {
    button(BUTTON_MENU);
    if (!settle(20) || !touch(label) || !touch(name)) return false;
    if (shown(name)) gameInput(INPUT_ESCAPE, 0, 0);  // the menu stays open behind the list
    return settle(20);
}

// The guide comes once in a new game, and again only from the menu.
static void firstGame(const char *assets, const char *dir) {
    setenv("BP_GUIDE", "1", 1);
    CHECK(start(assets, dir, 5));
    CHECK(shown("How to play")); CHECK(touch(" Play ")); CHECK(!shown("How to play"));
    button(BUTTON_EXPLORE); CHECK(settle(20)); CHECK(!shown("How to play"));
    button(BUTTON_MENU); CHECK(settle(20)); CHECK(touch("How to play")); CHECK(shown("Amulet of Yendor"));
    CHECK(touch(" Play "));
    button(BUTTON_MENU); CHECK(settle(20)); CHECK(touch("How to play")); CHECK(touch("What the signs mean")); CHECK(shown("scroll"));
    CHECK(touch(" Places ")); CHECK(shown("deadly lava")); CHECK(touch(" Creatures a-w ")); CHECK(shown("goblin"));
    CHECK(touch(" Creatures B-Z ")); CHECK(shown("dragon")); gameInput(INPUT_ESCAPE, 0, 0); CHECK(settle(20)); CHECK(!shown("dragon"));
    CHECK(gameStop(10000));
}

static void secondGame(const char *assets, const char *dir) {
    (void)assets;
    char command[PATH_MAX + 32];
    snprintf(command, sizeof command, "rm -f %s/*.broguesave", dir);
    CHECK(!system(command));
    setenv("BP_GUIDE", "1", 1);
    CHECK(start(assets, dir, 5)); CHECK(!shown("How to play"));
    CHECK(gameStop(10000));
}

// Everything again in Slovak: the display is translated, the record of the game is the same.
static void playInSlovak(const char *assets, const char *dir) {
    setenv("BP_LANG", "sk", 1);
    CHECK(start(assets, dir, 5));
    button(BUTTON_PACK); CHECK(settle(20)); CHECK(shown("šípok")); CHECK(shown("kožené brnenie"));
    CHECK(touch("dýka")); CHECK(shown("odložiť")); gameInput(INPUT_ESCAPE, 0, 0); CHECK(settle(20));
    gameInput(INPUT_ESCAPE, 0, 0); CHECK(settle(20));
    for (int i = 0; i < 30; i++) { button(BUTTON_EXPLORE); CHECK(settle(20)); confirmMessages(); }
    button(BUTTON_MENU); CHECK(settle(20)); CHECK(touch("Vysvetlivky znakov")); CHECK(touch("Tvory a-w")); CHECK(shown("ropucha"));
    CHECK(touch("Tvory B-Z")); CHECK(shown("drak")); gameInput(INPUT_ESCAPE, 0, 0); CHECK(settle(20));
    CHECK(!gameWantsUpdate());
    button(BUTTON_MENU); CHECK(settle(20)); CHECK(touch("Aktualizácie")); CHECK(gameWantsUpdate()); CHECK(!gameWantsUpdate());
    // another language and back from the list in the menu; the choice is kept
    CHECK(chooseLanguage("Jazyk", "Čeština")); CHECK(chooseLanguage("Jazyk", "Deutsch")); CHECK(chooseLanguage("Sprache", "Español"));
    CHECK(chooseLanguage("Idioma", "Français")); CHECK(chooseLanguage("Langue", "Slovenčina")); CHECK(chooseLanguage("Jazyk", "English"));
    button(BUTTON_MENU); CHECK(settle(20)); CHECK(shown("Language: English"));
    CHECK(touch("Save and exit")); CHECK(touch(" Yes ")); CHECK(gameFinished());
    CHECK(gameStop(10000));
}

static void languageIsKept(const char *assets, const char *dir) {
    setenv("BP_LANG", "sk", 1);
    CHECK(start(assets, dir, 5));
    button(BUTTON_PACK); CHECK(settle(20)); CHECK(shown("darts"));
    gameInput(INPUT_ESCAPE, 0, 0); CHECK(settle(20));
    CHECK(gameInSync());
    CHECK(gameStop(10000));
}

static void quitAndPlaySeed(const char *assets, const char *dir) {
    CHECK(start(assets, dir, 5));
    memcpy(before, pixels, sizeof before);
    button(BUTTON_MENU); CHECK(settle(20)); CHECK(touch("Quit and abandon")); CHECK(touch("Yes"));
    for (int i = 0; i < 10 && !shown("New Game"); i++) { gameInput(INPUT_TAP, 536, 700); CHECK(settle(20)); }
    CHECK(touch("Play"));
    CHECK(touch("eeded Game"));
    CHECK(typeText("5"));
    CHECK(!memcmp(before, pixels, sizeof before));   // the same dungeon
    CHECK(gameStop(10000));
}

int main(int argc, char **argv) {
    if (argc == 3 && !strcmp(argv[1], "--test")) {
        char dir[] = "/tmp/bp-test-XXXXXX";
        if (!mkdtemp(dir)) return 1;
        struct { const char *name; void (*part)(const char *, const char *); } parts[] = {
            {"play and quit", playAndQuit}, {"resume, close while walking", resumeAndCompare},
            {"crash", playAndCrash}, {"resume after a crash", resumeOnly}};
        for (int i = 0; i < 4; i++) {
            const int code = child(parts[i].part, argv[2], dir);
            printf("%s: %s, %d saved\n", parts[i].name, code ? "FAILED" : "ok", saves(dir));
            if (code || saves(dir) != 1) return 1;
        }
        struct { const char *name; void (*part)(const char *, const char *); } saving[] = {
            {"cancelled commands", cancelManyCommands}, {"closed inside a turn", closeInsideTurn},
            {"throw, take off, name, read", useThings}, {"quit, dungeon by number", quitAndPlaySeed},
            {"save from the menu", saveFromMenu}, {"quit from the title", quitToTitle}, {"keys of the reader", keys}};
        for (int i = 0; i < 7; i++) {
            char other[] = "/tmp/bp-test-XXXXXX";
            if (!mkdtemp(other)) return 1;
            int code = child(saving[i].part, argv[2], other);
            if (!code) code = child(resumeInSync, argv[2], other);
            printf("%s: %s\n", saving[i].name, code ? "FAILED" : "ok");
            if (code) return 1;
        }
        return 0;
    }
    if (argc == 3 && !strcmp(argv[1], "--test-sk")) {
        char dir[] = "/tmp/bp-test-XXXXXX";
        if (!mkdtemp(dir)) return 1;
        const int code = child(playInSlovak, argv[2], dir) || child(languageIsKept, argv[2], dir) || child(resumeInSync, argv[2], dir);
        printf("Slovak: %s\n", code ? "FAILED" : "ok");
        char other[] = "/tmp/bp-test-XXXXXX";
        if (code || !mkdtemp(other)) return 1;
        unsetenv("BP_LANG");
        const int guide = child(firstGame, argv[2], other) || child(resumeInSync, argv[2], other) || child(secondGame, argv[2], other);
        printf("guide: %s\n", guide ? "FAILED" : "ok");
        return guide;
    }
    if (argc == 6 && !strcmp(argv[1], "--long")) {  // ASSETS SAVES SEED STEPS: a long easy game, then save it
        if (!start(argv[2], argv[3], strtoull(argv[4], NULL, 10))) return 1;
        const char easy[] = "&y";
        for (const char *k = easy; *k; k++) { gameKey(*k); settle(20); }
        for (int i = 0; i < atoi(argv[5]) && !gameFinished(); i++) {
            button(BUTTON_EXPLORE); settle(30);
            if (i % 4 == 3) { gameKey('Z'); settle(30); }
            if (i % 6 == 5) { gameKey('>'); settle(30); gameKey('>'); settle(30); }
            if (i % 40 == 39) gameInput(INPUT_ESCAPE, 0, 0), settle(30);
        }
        save("/tmp", 999);
        return !gameStop(10000);
    }
    if (argc < 5) return 2;
    char out[PATH_MAX];
    if (!realpath(argv[4], out)) return 2;
    double t0 = now();
    if (!start(argv[1], argv[2], 12345)) return 1;
    printf("start %.0f ms\n", (now() - t0) * 1000);
    int n = 0;
    save(out, n++);
    for (char *s = strtok(argv[3], " "); s; s = strtok(NULL, " ")) {
        int x = 0, y = 0;
        t0 = now();
        if (*s == 'w') {
            for (int i = atoi(s + 1); i > 0 && !gameFinished(); i--) { button(BUTTON_EXPLORE); if (!settle(20)) return 3; }
        } else {
            sscanf(s + 1, "%d,%d", &x, &y);
            if (*s == ':') {  // :some_text touches "some text"
                for (char *c = s; *c; c++) if (*c == '_') *c = ' ';
                touch(s + 1);
                printf("%d %s\n", n, s);
                save(out, n++);
                continue;
            }
            if (*s == 't') gameInput(INPUT_TAP, x, y);
            else if (*s == 'h') gameInput(INPUT_HOLD, x, y);
            else if (*s == 'e') gameInput(INPUT_ESCAPE, 0, 0);
            else if (*s == '+') gameInput(INPUT_NEXT, 0, 0);
            else if (*s == '-') gameInput(INPUT_PREVIOUS, 0, 0);
            else button(*s == 'x' ? BUTTON_EXPLORE : *s == 'z' ? BUTTON_REST : *s == 's' ? BUTTON_SEARCH : *s == 'i' ? BUTTON_PACK : *s == 'M' ? BUTTON_MAP : *s == 'd' ? BUTTON_STAIRS : *s == 'T' ? BUTTON_THROW : BUTTON_MENU);
            if (!settle(20)) { printf("stuck after %s\n", s); return 3; }
        }
        printf("%d %s %.0f ms\n", n, s, (now() - t0) * 1000);
        save(out, n++);
    }
    printf("stop %d\n", gameStop(10000));
    return 0;
}
