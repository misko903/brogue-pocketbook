// Brogue for PocketBook: the display, touches and buttons of the reader (InkView).
#define _GNU_SOURCE
#include <inkview.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>

#include "platform.h"

#define APP_DIR   "/mnt/ext1/applications/brogue"
#define SAVES_DIR "/mnt/ext1/system/brogue"
#define TEST_DIR  "/mnt/ext1/system/brogue-test"
#define LOG_PATH  "/mnt/ext1/system/brogue.log"

enum { POLL_MS = 20, FULL_EVERY = 15, STOP_MS = 8000, LOG_LIMIT = 512 * 1024 };

static uint8_t *pixels;
static int width, height, partials;
static bool running, held, keyboardOpen, polling, testRun, firstShown;
static long inputAt, startedAt;

static long nowMs(void) {
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return t.tv_sec * 1000L + t.tv_nsec / 1000000L;
}

static void logLine(const char *line) {
    struct stat st;
    FILE *f = fopen(LOG_PATH, stat(LOG_PATH, &st) == 0 && st.st_size > LOG_LIMIT ? "w" : "a");
    if (!f) return;
    char stamp[32];
    const time_t t = time(NULL);
    struct tm local;
    strftime(stamp, sizeof stamp, "%Y-%m-%d %H:%M:%S", localtime_r(&t, &local));
    fprintf(f, "%s %s\n", stamp, line);
    fclose(f);
}

static void logf_(const char *format, ...) {
    char line[256];
    va_list args;
    va_start(args, format);
    vsnprintf(line, sizeof line, format, args);
    va_end(args);
    logLine(line);
}

static void showPicture(void) {
    Stretch(pixels, IMAGE_GRAY8, width, height, width, 0, 0, width, height, 0);
}

static void poll(void);
static void startPolling(void);
static char typed[128];

static void keyboardClosed(char *text) {
    keyboardOpen = false;
    if (!running) return;
    gameText(text);
    startPolling();
}

// Opens the keyboard of the reader when the game asks for a name or a number.
static void offerKeyboard(void) {
    static char question[160];
    int maxLength;
    bool numbers;
    if (keyboardOpen || !gameAsksText(question, sizeof question, typed, sizeof typed, &maxLength, &numbers)) return;
    keyboardOpen = true;
    if (maxLength > (int)sizeof typed - 1) maxLength = sizeof typed - 1;
    OpenKeyboard(question, typed, maxLength, numbers ? KBD_NUMERIC : KBD_ENTEXT, keyboardClosed);
}

static void startPolling(void) {
    if (polling) return;
    polling = true;
    SetHardTimer("brogue_poll", poll, POLL_MS);
}

// Only while the game works; a waiting game costs no battery.
static void poll(void) {
    polling = false;
    if (!running) return;
    const bool waiting = gameWaiting();  // asked first: then its last picture is ready
    Rect r;
    bool newLevel = false;
    if (gameTakeFrame(pixels, &r, &newLevel)) {
        const long computed = nowMs();
        showPicture();
        if (newLevel || ++partials >= FULL_EVERY) {
            partials = 0;
            FullUpdate();
        } else {
            PartialUpdate(r.x, r.y, r.w, r.h);
        }
        const long done = nowMs();
        if (waiting && !firstShown) {
            firstShown = true;
            logf_("ready after %ld ms", done - startedAt);
        } else if (waiting && inputAt) {
            logf_("touch: game %ld ms, drawing %ld ms, area %dx%d", computed - inputAt, done - computed, r.w, r.h);
        }
    }
    if (gameFinished()) {
        logLine("the game has ended");
        CloseApp();
        return;
    }
    if (waiting) {
        inputAt = 0;
        offerKeyboard();
    } else {
        startPolling();
    }
}

static void input(InputKind kind, int x, int y) {
    if (!running || keyboardOpen) return;
    if (!inputAt) inputAt = nowMs();
    gameInput(kind, x, y);
    startPolling();
}

static bool copyFile(const char *from, const char *to) {
    FILE *in = fopen(from, "rb"), *out = in ? fopen(to, "wb") : NULL;
    char buffer[4096];
    bool ok = in && out;
    for (size_t n; ok && (n = fread(buffer, 1, sizeof buffer, in)) > 0;) ok = fwrite(buffer, 1, n, out) == n;
    if (out && fclose(out)) ok = false;
    if (in) fclose(in);
    return ok;
}

static void start(void) {
    width = ScreenWidth();
    height = ScreenHeight();
    pixels = malloc((size_t)width * (size_t)height);
    startedAt = nowMs();
    logf_("start %s%s, reader %s, firmware %s, display %dx%d", BP_VERSION, testRun ? " (loading test)" : "",
          GetDeviceModel() ? GetDeviceModel() : "?", GetSoftwareVersion() ? GetSoftwareVersion() : "?", width, height);
    const char *saves = testRun ? TEST_DIR : SAVES_DIR;
    mkdir(saves, 0755);
    const char *file = NULL;
    if (testRun) {  // the long sample game, from its beginning every time and away from the real saves
        file = "test.broguesave";
        if (!copyFile(APP_DIR "/test.broguesave", TEST_DIR "/test.broguesave")) logLine("test game missing");
    }
    const GameOptions options = {width, height, APP_DIR, saves, file, 0, logLine};
    running = pixels && gameStart(&options);
    if (!running) {
        Message(ICON_ERROR, "Brogue", "The game could not start. Unpack the whole zip again, please.\n" LOG_PATH, 10000);
        CloseApp();
        return;
    }
    startPolling();
}

static int handler(int type, int par1, int par2) {
    switch (type) {
        case EVT_INIT:
            SetPanelType(PANEL_DISABLED);
            break;
        case EVT_SHOW:
            if (!running && !firstShown) {
                ClearScreen();
                start();
            } else if (running) {  // back from the background or from a system dialog
                showPicture();
                FullUpdate();
                partials = 0;
            }
            break;
        case EVT_POINTERDOWN:
            held = false;
            break;
        case EVT_POINTERLONG:
            held = true;
            input(INPUT_HOLD, par1, par2);
            break;
        case EVT_POINTERUP:
            if (!held) input(INPUT_TAP, par1, par2);
            held = false;
            break;
        case EVT_KEYPRESS:
            if (par1 == IV_KEY_HOME) CloseApp();
            else if (par1 == IV_KEY_BACK || par1 == IV_KEY_MENU) input(INPUT_ESCAPE, 0, 0);
            else if (par1 == IV_KEY_PREV || par1 == IV_KEY_NEXT || par1 == IV_KEY_LEFT || par1 == IV_KEY_RIGHT)
                input(INPUT_TOGGLE_MAP, 0, 0);
            break;
        case EVT_EXIT:
            if (running) {
                running = false;
                logLine(gameStop(STOP_MS) ? "exit" : "exit without waiting for the game");
            }
            break;
        default:
            break;
    }
    return 0;
}

int main(int argc, char **argv) {
    testRun = argc > 1 && !strcmp(argv[1], "--test-load");
    InkViewMain(handler);
    return 0;
}
