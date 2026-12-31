// Brogue for PocketBook: the display, touches and buttons of the reader (InkView).
#define _GNU_SOURCE
#include <dlfcn.h>
#include <inkview.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>

#include "lang.h"
#include "menu.h"
#include "net.h"
#include "platform.h"
#include "update.h"

#define ROOT      "/mnt/ext1"
#define APP_DIR   "/mnt/ext1/applications/brogue"
#define SAVES_DIR "/mnt/ext1/system/brogue"
#define TEST_DIR  "/mnt/ext1/system/brogue-test"
#define ZIP_PATH  APP_DIR "/update.part"
#define CA_PATH   APP_DIR "/cacert.pem"
#define LOG_PATH  "/mnt/ext1/system/brogue.log"
#define VIEW_PATH "/mnt/ext1/system/config/desktop/view.json"

enum { POLL_MS = 1, WAIT_MS = 60, FULL_EVERY = 15, STOP_MS = 8000, LOG_LIMIT = 512 * 1024 };

static uint8_t *pixels;
static int width, height, partials;
static bool running, held, keyboardOpen, polling, firstShown;
static long inputAt, startedAt, cpuAt;
static int sleepMode;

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

// --- updates; only when the player asks for them in the menu ---

static Release release;

static void tell(int icon, const char *text) { Message(icon, "Brogue", text, 10000); }

static void failed(const char *what, const char *why) {
    logf_("update: %s: %s", what, why);
    tell(ICON_WARNING, tr(what));
}

static void updateAnswer(int button) {
    if (button != 1 || !running) return;
    char error[200] = "", sha[65];
    ShowHourglass();
    const bool loaded = netFile(release.url, ZIP_PATH, CA_PATH, error, sizeof error);
    const bool right = loaded && sha256File(ZIP_PATH, sha) && !strcasecmp(sha, release.sha256);
    const bool installed = right && installPackage(ZIP_PATH, ROOT, error, sizeof error);
    remove(ZIP_PATH);
    HideHourglass();
    if (!loaded) failed("The new version could not be downloaded.", error);
    else if (!right) failed("The downloaded file is damaged. Try it again later, please.", sha);
    else if (!installed) failed("The new version could not be installed.", error);
    else {
        logf_("update: %s installed", release.version);
        Dialog(ICON_INFORMATION, "Brogue", tr("The new version is installed. The game will be saved and closed, then start it again."), "OK", NULL, (iv_dialoghandler)CloseApp);
    }
}

static void lookForUpdate(void) {
    static char text[300];
    char error[200] = "";
    if (!(QueryNetwork() & NET_CONNECTED) && NetConnect(NULL) != NET_OK) {
        failed("There is no connection to the internet.", "NetConnect");
        return;
    }
    ShowHourglass();
    char *json = netText(UPDATE_API, CA_PATH, error, sizeof error);
    HideHourglass();
    const bool found = json && newestRelease(json, &release);
    free(json);
    if (!found) {
        failed("The list of versions could not be loaded.", error[0] ? error : "no release in the answer");
        return;
    }
    logf_("update: newest %s, installed %s", release.version, BP_VERSION);
    if (compareVersions(release.version, BP_VERSION) <= 0) {
        snprintf(text, sizeof text, "%s %s", tr("You have the newest version."), BP_VERSION);
        tell(ICON_INFORMATION, text);
        return;
    }
    snprintf(text, sizeof text, "%s %s\n%s %s", tr("There is a new version:"), release.version, tr("You have:"), BP_VERSION);
    static char yes[40], no[40];
    snprintf(yes, sizeof yes, "%s", tr("Install"));
    snprintf(no, sizeof no, "%s", tr("Later"));
    Dialog(ICON_QUESTION, "Brogue", text, yes, no, updateAnswer);
}

// While this thread waits for events, the reader lets the processor sleep or run slowly, and the thread of the game with
// it. So the reader stays awake and this thread waits for the game, as long as the game works.
static void stayAwake(bool awake) {
    static bool now;
    if (awake != now) iv_sleepmode(awake ? 0 : sleepMode);
    now = awake;
}

static void startPolling(void) {
    if (polling) return;
    polling = true;
    stayAwake(true);
    SetHardTimer("brogue_poll", poll, POLL_MS);
}

// Packages up to 0.3.0 had a second application, which measured the speed with a sample game.
static void removeTestApplication(void) {
    static const char *const files[] = {ROOT "/applications/brogue-test.app", APP_DIR "/test.broguesave", TEST_DIR "/test.broguesave"};
    for (int i = 0; i < 3; i++) remove(files[i]);
    rmdir(TEST_DIR);  // only when nothing else is there
}

// Up to 0.3.12 these had names of texts, so the reader showed them among the books. Packages only add files.
static void removeOldTexts(void) {
    static const char *const names[] = {"lang/sk", "lang/cs", "lang/de", "lang/fr", "lang/es", "DejaVu-LICENSE", "ICON-LICENSE", "README"};
    for (int i = 0; i < 8; i++) {
        char path[120], fresh[120];
        snprintf(fresh, sizeof fresh, APP_DIR "/%s%s", names[i], i < 5 ? ".lang" : "");
        snprintf(path, sizeof path, APP_DIR "/%s%s", names[i], i < 7 ? ".txt" : ".md");
        if (!access(fresh, F_OK) && !remove(path)) logf_("removed %s", path);
    }
    remove(APP_DIR "/update.zip");
}

// Only while the game works; a waiting game costs no battery.
static void poll(void) {
    polling = false;
    if (!running) return;
    const bool waiting = gameWaitDone(WAIT_MS);  // asked first: then its last picture is ready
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
            confirmUpdate(APP_DIR);
            removeTestApplication();
            removeOldTexts();
            if (fixMenu(VIEW_PATH, APP_DIR "/menu.moved")) logLine("menu: changed");
            logf_("ready after %ld ms", done - startedAt);
        } else if (waiting && inputAt) {
            logf_("touch: game %ld ms, processor %ld ms, drawing %ld ms, area %dx%d", computed - inputAt, gameCpuMs() - cpuAt, done - computed, r.w, r.h);
        }
    }
    if (gameFinished()) {
        logLine("the game has ended");
        CloseApp();
        return;
    }
    if (waiting) {
        stayAwake(false);
        inputAt = 0;
        offerKeyboard();
        if (gameWantsUpdate()) lookForUpdate();
    } else {
        startPolling();
    }
}

static void input(InputKind kind, int x, int y) {
    if (!running || keyboardOpen) return;
    if (!inputAt) {
        inputAt = nowMs();
        cpuAt = gameCpuMs();
    }
    gameInput(kind, x, y);
    startPolling();
}

// How fast the processor may run, for the log.
static void logClock(void) {
    static const char *const names[] = {"scaling_governor", "scaling_min_freq", "scaling_max_freq", "scaling_cur_freq"};
    char text[160];
    int n = snprintf(text, sizeof text, "sleep mode %d, processor", sleepMode);
    for (int i = 0; i < 4; i++) {
        char path[80], value[24] = "?";
        snprintf(path, sizeof path, "/sys/devices/system/cpu/cpu0/cpufreq/%s", names[i]);
        FILE *f = fopen(path, "r");
        if (f) {
            if (fscanf(f, "%23s", value) != 1) strcpy(value, "?");
            fclose(f);
        }
        n += snprintf(text + n, sizeof text - (size_t)n, " %s", value);
    }
    logLine(text);
}

static void start(void) {
    width = ScreenWidth();
    height = ScreenHeight();
    pixels = malloc((size_t)width * (size_t)height);
    startedAt = nowMs();
    logf_("start %s (" BP_PLATFORM "), reader %s, firmware %s, display %dx%d", BP_VERSION,
          GetDeviceModel() ? GetDeviceModel() : "?", GetSoftwareVersion() ? GetSoftwareVersion() : "?", width, height);
    sleepMode = GetSleepmode();
    logClock();
    mkdir(SAVES_DIR, 0755);
    static char language[3];
    snprintf(language, sizeof language, "%.2s", currentLang() ? currentLang() : "en");
    const GameOptions options = {width, height, APP_DIR, SAVES_DIR, NULL, language, true, true, 0, logLine};
    running = pixels && gameStart(&options);
    if (!running) {
        Message(ICON_ERROR, "Brogue", "The game could not start. Unpack the whole zip again, please.\n" LOG_PATH, 10000);
        CloseApp();
        return;
    }
    startPolling();
}

// Dark mode: firmware 6.8 and newer turns the colours of the display around by itself, but only for an application that
// says it can bear it. Older firmware and the SDK do not have these calls, so the game has to start without them.
enum { CAN_BE_DARK = 1, EVENT_DARK_CHANGED = 268 };  // APP_CAPABILITY_SUPPORT_SCREEN_INVERSION, EVT_SCREEN_INVERSION_MODE_CHANGED

static bool isDark(void) {
    bool (*dark)(void);
    *(void **)&dark = dlsym(RTLD_DEFAULT, "IvGetScreenModeInversion");
    return dark && dark();
}

static void allowDark(void) {
    void (*allow)(int);
    *(void **)&allow = dlsym(RTLD_DEFAULT, "IvSetAppCapability");
    if (allow) allow(CAN_BE_DARK);
    logf_("dark mode: %s", !allow ? "not in this firmware" : isDark() ? "on" : "off");
}

static void key(int code) {
    logf_("key 0x%02x", code);
    switch (code) {
        case IV_KEY_HOME: CloseApp(); break;
        case IV_KEY_BACK: input(INPUT_ESCAPE, 0, 0); break;
        case IV_KEY_MENU: input(INPUT_MENU, 0, 0); break;
        case IV_KEY_NEXT: case IV_KEY_NEXT2: case IV_KEY_RIGHT: case IV_KEY_DOWN: input(INPUT_NEXT, 0, 0); break;
        case IV_KEY_PREV: case IV_KEY_PREV2: case IV_KEY_LEFT: case IV_KEY_UP: input(INPUT_PREVIOUS, 0, 0); break;
        default: break;
    }
}

static int handler(int type, int par1, int par2) {
    switch (type) {
        case EVT_INIT:
            SetPanelType(PANEL_DISABLED);
            allowDark();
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
        case EVENT_DARK_CHANGED:  // the picture stays the same, the reader only has to show all of it again
            logf_("dark mode: %s", isDark() ? "on" : "off");
            FullUpdate();
            partials = 0;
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
            key(par1);
            break;
        case EVT_EXIT:
            if (running) {
                running = false;
                stayAwake(false);
                logLine(gameStop(STOP_MS) ? "exit" : "exit without waiting for the game");
            }
            break;
        default:
            break;
    }
    return 0;
}

int main(int argc, char **argv) {
    if (argc == 2 && !strcmp(argv[1], "--check")) return 0;  // assets/brogue.sh asks if the libraries load
    InkViewMain(handler);
    return 0;
}
