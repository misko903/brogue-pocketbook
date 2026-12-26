#define _GNU_SOURCE
#include "platform.h"

#include <dirent.h>
#include <errno.h>
#include <pthread.h>
#include <stdarg.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>

#include "engine_platform.h"
#include "GlobalsBase.h"
#include "lang.h"

// Brogue's main.c is not used; these are the globals it would define.
struct brogueConsole currentConsole;
char dataDirectory[BROGUE_FILENAME_MAX] = ".";
boolean serverMode = false;
boolean nonInteractivePlayback = false;
boolean hasGraphics = false;
enum graphicsModes graphicsMode = TEXT_GRAPHICS;
boolean isCsvFormat = false;

boolean tryParseUint64(char *str, uint64_t *num) {
    char *end;
    errno = 0;
    const unsigned long long n = strtoull(str, &end, 10);
    if (errno || end == str || *end || *str == '-') return false;
    *num = n;
    return true;
}

typedef struct { enum eventTypes type; long a, b; } QueuedEvent;
enum { QUEUE_SIZE = 512, FLUSH_EVERY = 10, GAME_STACK = 8 * 1024 * 1024 };

static GameOptions opt;
static pthread_t thread;
static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t wake;
static QueuedEvent queue[QUEUE_SIZE];
static int queued;
static volatile bool stopping;
static bool waiting, finished, started;
static bool wholeMap, redraw, examining;
static long pressAgain;          // a key that only proposes a place first, and goes there when pressed again
static int leaveCursor;          // how many times the cursor may still be taken off the map
static int inputsSinceFlush;

static Screen screen;            // written by the game thread only
static Layout layout;            // of the picture in `frame`; under the lock
static uint8_t *frame, *work, *taken;
static bool frameNew, everTaken;
static int frameDepth, takenDepth;

static void say(const char *format, ...) {
    char line[256];
    va_list args;
    va_start(args, format);
    vsnprintf(line, sizeof line, format, args);
    va_end(args);
    if (opt.log) opt.log(line);
}

static long nowMs(void) {
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return t.tv_sec * 1000L + t.tv_nsec / 1000000L;
}

// --- picture ----------------------------------------------------------------------------------

static CellKind kindOf(enum displayGlyph g) {
    switch ((int)g) {
        case 0: case ' ': return KIND_EMPTY;
        case G_PLAYER: return KIND_PLAYER;
        case G_WALL: case G_WALL_TOP: case G_GRANITE: return KIND_WALL;
        case G_FLOOR: case G_FLOOR_ALT: case G_CARPET: return KIND_FLOOR;
        case G_LIQUID: return KIND_LIQUID;
        case G_FIRE: return KIND_FIRE;
        case G_CHASM: return KIND_CHASM;
        case G_TRAP: return KIND_TRAP;
        case G_AMULET: case G_ARMOR: case G_BEDROLL: case G_CHARM: case G_DEWAR: case G_EGG: case G_FOOD:
        case G_GEM: case G_BLOODWORT_POD: case G_GOLD: case G_KEY: case G_POTION: case G_RING: case G_SCROLL:
        case G_STAFF: case G_WAND: case G_WEAPON: return KIND_ITEM;
        default: return g < 128 || isEnvironmentGlyph(g) ? KIND_TERRAIN : KIND_CREATURE;
    }
}

// Characters that DejaVu Sans Mono does not have.
static uint32_t replaceMissing(uint32_t c) {
    switch (c) {
        case U_NEUTER: return 0x2126;             // totem: ohm sign
        case U_CIRCLE: return 0x25CB;             // ring: white circle
        case U_CIRCLE_BARS: return 0x25BC;        // malevolent: triangle down
        case U_FILLED_CIRCLE_BARS: return 0x25B2; // benevolent: triangle up
        case U_LEFT_TRIANGLE: return 0x25C0;
        default: return c;
    }
}

static void pb_plotChar(enum displayGlyph g, short x, short y, short fr, short fg, short fb, short br, short bg, short bb) {
    if (x < 0 || y < 0 || x >= GRID_W || y >= GRID_H) return;
    Cell *c = &screen.cells[y][x];
    if ((int)g >= TEXT_GLYPH) c->ch = (uint32_t)g - TEXT_GLYPH;
    else c->ch = g < 128 ? (uint32_t)g : replaceMissing(glyphToUnicode(g));
    c->kind = (uint8_t)((int)g >= TEXT_GLYPH ? KIND_TERRAIN : kindOf(g));
    if ((int)g == TEXT_GLYPH + 0x2248) c->kind = KIND_FIRE;  // lava among the explained signs: white on black as on the map
    if (c->kind == KIND_EMPTY && br + bg + bb > 0) c->kind = KIND_FLOOR;  // seen, but with nothing to draw
    c->fore[0] = (uint8_t)fr; c->fore[1] = (uint8_t)fg; c->fore[2] = (uint8_t)fb;
    c->back[0] = (uint8_t)br; c->back[1] = (uint8_t)bg; c->back[2] = (uint8_t)bb;
}

static void fillStatus(void) {
    char line[160];
    screen.status[0][0] = screen.status[1][0] = 0;
    if (!rogue.gameInProgress || rogue.playbackMode) return;
    snprintf(line, sizeof line, "HP %d/%d  Str %d  Armor %d  Depth %d  Gold %ld", player.currentHP,
             player.info.maxHP, rogue.strength - player.weaknessAmount, (int)displayedArmorValue(), rogue.depthLevel, (long)rogue.gold);
    snprintf(screen.status[0], sizeof screen.status[0], "%s", tr(line));
    // the nearest visible enemy
    creature *nearest = NULL;
    int best = 1000;
    for (creatureIterator it = iterateCreatures(monsters); hasNextCreature(it);) {
        creature *m = nextCreature(&it);
        const int d = max(abs(m->loc.x - player.loc.x), abs(m->loc.y - player.loc.y));
        if (d < best && canSeeMonster(m) && monstersAreEnemies(&player, m)) {
            best = d;
            nearest = m;
        }
    }
    if (nearest && nearest->info.maxHP > 0) {
        snprintf(line, sizeof line, "%s: %d%% health%s", nearest->info.monsterName,
                 max(1, nearest->currentHP * 100 / nearest->info.maxHP),
                 nearest->creatureState == MONSTER_SLEEPING ? ", asleep" : "");
        snprintf(screen.status[1], sizeof screen.status[1], "%s", tr(line));
        langCapital(screen.status[1]);
    }
}

// Lava and gas are told apart only by colour in the game, and what is remembered is all bluish there.
// Shows nothing that the player has not seen.
static void markDangers(void) {
    for (int x = 0; x < MAP_W; x++) {
        for (int y = 0; y < MAP_H; y++) {
            const pos loc = {x, y};
            const pcell *p = pmapAt(loc);
            const bool seen = playerCanSee(x, y);
            Cell *c = &screen.cells[MAP_Y + y][MAP_X + x];
            c->deadly = c->kind == KIND_LIQUID && ((seen ? terrainFlags(loc) : memoryAt(loc)->rememberedTerrainFlags) & T_LAVA_INSTA_DEATH);
            c->gas = seen && p->layers[GAS] && p->volume > 0;
        }
    }
}

static void present(void) {
    int top = 0;  // only the window on top is shown
    for (int y = MAP_Y; y < MAP_Y + MAP_H; y++)
        for (int x = 0; x < GRID_W; x++) top = max(top, OVERLAY_LAYER(displayBuffer.cells[x][y].opacity));
    for (int y = 0; y < GRID_H; y++) {
        for (int x = 0; x < GRID_W; x++) {
            const char mark = displayBuffer.cells[x][y].opacity;
            screen.cells[y][x].window = top > 0 && OVERLAY_LAYER(mark) == top;
            screen.cells[y][x].blank = screen.cells[y][x].window && OVERLAY_BLANK(mark);
        }
    }
    Rect win;
    if (top > 0 && windowBounds(&screen, &win)) {  // text written into the window after it was drawn
        for (int y = win.y + 1; y < win.y + win.h - 1; y++)
            for (int x = win.x + 1; x < win.x + win.w - 1; x++)
                if (!displayBuffer.cells[x][y].opacity) screen.cells[y][x].window = true;
    }
    if (!rogue.gameInProgress && !windowBounds(&screen, &win)) {
        // high scores and the like are written straight on an empty screen: show their text as a window
        for (int y = MAP_Y; y < GRID_H; y++)
            for (int x = 0; x < GRID_W; x++) screen.cells[y][x].window = screen.cells[y][x].ch > ' ';
    }
    screen.playerX = player.loc.x;
    screen.playerY = player.loc.y;
    screen.wholeMap = wholeMap;
    screen.question = rogue.gameInProgress && !rogue.playbackMode && !waitingForTurn;
    screen.gridButtonCount = 0;
    for (int i = 0; i < touchButtonCount && i < GRID_BUTTONS_MAX; i++) {
        const touchButton *b = &touchButtons[i];
        const int x0 = max(b->x, 0), x1 = min(b->x + b->width, GRID_W);
        if (x1 > x0 && b->y >= 0 && b->y < GRID_H) screen.gridButtons[screen.gridButtonCount++] = (GridButton){x0, b->y, x1 - x0};
    }
    markDangers();
    fillStatus();
    Layout l;
    layoutScreen(&screen, opt.width, opt.height, &l);
    drawScreen(&screen, &l, work);
    pthread_mutex_lock(&lock);
    uint8_t *t = frame;
    frame = work;
    work = t;
    layout = l;
    frameDepth = rogue.depthLevel;
    frameNew = true;
    pthread_mutex_unlock(&lock);
}

bool gameTakeFrame(uint8_t *pixels, Rect *changed, bool *newLevel) {
    pthread_mutex_lock(&lock);
    bool any = false;
    if (frameNew) {
        frameNew = false;
        any = true;
        if (everTaken) any = changedArea(frame, taken, opt.width, opt.height, changed);
        else *changed = (Rect){0, 0, opt.width, opt.height};
        *newLevel = !everTaken || frameDepth != takenDepth;
        if (any) {
            memcpy(taken, frame, (size_t)opt.width * (size_t)opt.height);
            memcpy(pixels, frame, (size_t)opt.width * (size_t)opt.height);
        }
        everTaken = true;
        takenDepth = frameDepth;
    }
    pthread_mutex_unlock(&lock);
    return any;
}

// --- input ------------------------------------------------------------------------------------

static void push(enum eventTypes type, long a, long b) {
    if (queued < QUEUE_SIZE) queue[queued++] = (QueuedEvent){type, a, b};
}

static void click(int x, int y) {
    push(MOUSE_ENTERED_CELL, x, y);  // the game goes there at once instead of asking about the route
    push(MOUSE_DOWN, x, y);
    push(MOUSE_UP, x, y);
}

// The Menu button of the game has no key: click where the game has drawn it.
static void clickMenu(void) {
    const int y = GRID_H - 1;
    for (int x = MAP_X; x + 3 < GRID_W; x++) {
        if (screen.cells[y][x].ch == 'M' && screen.cells[y][x + 1].ch == 'e' && screen.cells[y][x + 2].ch == 'n') {
            click(x, y);
            return;
        }
    }
}

static void toggleMap(void) {
    wholeMap = !wholeMap;
    redraw = true;
}

static void pressTwice(long key) {
    pressAgain = key;
    push(KEYSTROKE, key, 0);
}

// The page keys turn pages and go through the items of the pack; on the map the next page explores and the
// previous one shows the whole level. A place to throw at is only touched.
static void pageKey(bool next) {
    if (layout.more) push(KEYSTROKE, ESCAPE_KEY, 0);
    else if (layout.window) push(KEYSTROKE, next ? DOWN_ARROW : UP_ARROW, 0);
    else if (!next) toggleMap();
    else if (!layout.question) pressTwice(EXPLORE_KEY);
}

void gameInput(InputKind kind, int px, int py) {
    pthread_mutex_lock(&lock);
    if (!waiting) {  // still busy: one more touch only interrupts a long walk
        if (!queued) push(KEYSTROKE, ESCAPE_KEY, 0);
        pthread_mutex_unlock(&lock);
        return;
    }
    // while the game waits, its thread does not touch `screen`
    const Tap t = tapAt(&layout, px, py);
    examining = false;
    pressAgain = 0;
    if (kind == INPUT_ESCAPE) {
        push(KEYSTROKE, ESCAPE_KEY, 0);
    } else if (kind == INPUT_NEXT || kind == INPUT_PREVIOUS) {
        pageKey(kind == INPUT_NEXT);
    } else if (kind == INPUT_MENU) {
        if (layout.window || layout.question || layout.more) push(KEYSTROKE, ESCAPE_KEY, 0);
        else clickMenu();
    } else if (kind == INPUT_HOLD) {
        if (t.kind == TAP_CELL && !layout.window) {
            examining = true;
            push(MOUSE_ENTERED_CELL, t.x, t.y);
        }
    } else if (t.kind == TAP_CELL) {
        click(t.x, t.y);
    } else if (t.kind == TAP_OUTSIDE) {
        push(KEYSTROKE, ESCAPE_KEY, 0);
    } else if (t.kind == TAP_BUTTON) {
        if (t.button == BUTTON_EXPLORE) pressTwice(EXPLORE_KEY);
        else if (t.button == BUTTON_STAIRS) pressTwice(DESCEND_KEY);
        else if (t.button == BUTTON_MAP) toggleMap();
        else if (t.button == BUTTON_REST) push(KEYSTROKE, AUTO_REST_KEY, 0);
        else if (t.button == BUTTON_SEARCH) push(KEYSTROKE, SEARCH_KEY, 0);
        else if (t.button == BUTTON_THROW) push(KEYSTROKE, THROW_KEY, 0);
        else if (t.button == BUTTON_PACK) push(KEYSTROKE, INVENTORY_KEY, 0);
        else clickMenu();
    }
    if (queued || redraw) {
        waiting = false;
        leaveCursor = 2;
        pthread_cond_broadcast(&wake);
    }
    pthread_mutex_unlock(&lock);
}

// Message texts of the game carry colours: an escape character and three bytes.
static void plainText(const char *from, int length, char *to, int size) {
    int n = 0;
    for (int i = 0; i < length && from[i] && n < size - 1; i++) {
        if (from[i] == COLOR_ESCAPE) i += 3;
        else to[n++] = from[i];
    }
    to[n] = 0;
}

bool gameAsksText(char *question, int questionSize, char *entry, int entrySize, int *maxLength, bool *numbersOnly) {
    pthread_mutex_lock(&lock);
    const bool asks = waiting && !finished && textRequest.active;
    if (asks) {
        plainText(tr(textRequest.prompt), 1000, question, questionSize);
        plainText(textRequest.entry, textRequest.entryLength, entry, entrySize);
        *maxLength = textRequest.maxLength;
        *numbersOnly = textRequest.numbersOnly;
    }
    pthread_mutex_unlock(&lock);
    return asks;
}

void gameText(const char *text) {
    pthread_mutex_lock(&lock);
    if (waiting && textRequest.active) {
        if (text) {
            for (int i = 0; i < textRequest.entryLength; i++) push(KEYSTROKE, DELETE_KEY, 0);
            for (int n = 0; *text && n < textRequest.maxLength; text++) {
                if (*text < ' ' || *text > '~' || (textRequest.numbersOnly && (*text < '0' || *text > '9'))) continue;
                push(KEYSTROKE, *text, 0);
                n++;
            }
        }
        push(KEYSTROKE, text ? RETURN_KEY : ESCAPE_KEY, 0);
        waiting = false;
        pthread_cond_broadcast(&wake);
    }
    pthread_mutex_unlock(&lock);
}

bool gameFind(const char *text, int *px, int *py) {
    uint32_t wanted[GRID_W];
    int n = 0;
    for (short i = 0; text[i] && n < GRID_W; i++) {
        const uint32_t g = (uint32_t)textGlyph(text, &i);
        wanted[n++] = g >= TEXT_GLYPH ? g - TEXT_GLYPH : g;
    }
    bool found = false;
    pthread_mutex_lock(&lock);
    const Rect r = layout.shown;
    for (int y = r.y; waiting && !found && y < r.y + r.h; y++) {
        for (int x = r.x; !found && x + n <= r.x + r.w; x++) {
            int i = 0;
            for (; i < n; i++) {
                const Cell *c = &screen.cells[y][x + i];
                if (c->window != layout.window || (c->blank ? ' ' : c->ch) != wanted[i]) break;
            }
            if (i < n) continue;
            found = true;
            *px = layout.originX + (x + n / 2 - r.x) * layout.cellW + layout.cellW / 2;
            *py = layout.originY + (layout.rowTop[y - r.y] + layout.rowTop[y - r.y + 1]) / 2;
        }
    }
    pthread_mutex_unlock(&lock);
    return found;
}

// --- language and updates, called by the engine ---

static const char *const LANGUAGE_FILE = "language";  // in the directory with the saved games
static char languages[512];
static bool wantsUpdate;

void upperCaseUtf8(char *c) { langCapital(c); }

enum { LANGUAGES = 32 };
static Language available[LANGUAGES];

const char *languageName(void) { return langList(languages, available, LANGUAGES) > 1 ? langName() : NULL; }

short languageList(const char *names[], short most, short *current) {
    const int count = langList(languages, available, min(most, LANGUAGES));
    for (int i = 0; i < count; i++) {
        names[i] = available[i].name;
        if (!strcmp(available[i].code, langCode())) *current = (short)i;
    }
    return (short)count;
}

void setLanguage(short i) {
    if (!langLoad(languages, available[i].code)) return;
    FILE *f = fopen(LANGUAGE_FILE, "w");
    if (f) { fprintf(f, "%s\n", available[i].code); fclose(f); }
    say("language %s", available[i].code);
}

// The guide opens by itself once, before the first step of the first new game.
static bool guideIsDue(void) {
    static const char *const SEEN = "guide";  // a file in the directory with the saved games
    static bool asked;
    if (asked || !opt.guide || !waitingForTurn || rogue.playbackMode) return false;
    asked = true;
    if (rogue.absoluteTurnNumber || !access(SEEN, F_OK)) return false;
    FILE *f = fopen(SEEN, "w");
    if (f) fclose(f);
    return true;
}

static void chooseLanguage(void) {
    char chosen[16] = "";
    snprintf(languages, sizeof languages, "%s/lang", opt.assets);
    FILE *f = fopen(LANGUAGE_FILE, "r");
    if (f) {
        if (fscanf(f, "%15s", chosen) != 1) chosen[0] = 0;
        fclose(f);
    }
    if (!chosen[0] && opt.language) snprintf(chosen, sizeof chosen, "%s", opt.language);
    if (!chosen[0] || !langLoad(languages, chosen)) langLoad(languages, "en");
    say("language %s", langCode());
}

boolean canUpdate(void) { return opt.updates; }
void askForUpdate(void) { wantsUpdate = true; }

bool gameWantsUpdate(void) {
    pthread_mutex_lock(&lock);
    const bool wants = waiting && wantsUpdate;
    if (wants) wantsUpdate = false;
    pthread_mutex_unlock(&lock);
    return wants;
}

bool gameInSync(void) { return !rogue.playbackOOS; }

void gameKey(long key) {
    pthread_mutex_lock(&lock);
    if (waiting) {
        examining = false;
        pressAgain = 0;
        push(KEYSTROKE, key, 0);
        waiting = false;
        leaveCursor = 0;
        pthread_cond_broadcast(&wake);
    }
    pthread_mutex_unlock(&lock);
}

static void endThread(void) {
    pthread_mutex_lock(&lock);
    finished = true;
    waiting = true;
    pthread_cond_broadcast(&wake);
    pthread_mutex_unlock(&lock);
    pthread_exit(NULL);
}

static void saveAndEnd(void) {
    pthread_mutex_unlock(&lock);
    // a loading game is untouched on the disk; only a running one is saved
    if (!rogue.playbackMode) quitImmediately();
    say("saved on exit");
    endThread();
}

// Called with the lock held, leaves without it. A game saved inside a turn could not be loaded again, so the
// open questions and messages are first dismissed, until the game waits for the next command.
static void closeGame(rogueEvent *e) {
    static int dismissed;
    if (waitingForTurn || !rogue.recording || rogue.playbackMode || !rogue.gameInProgress || dismissed >= 300) {
        if (dismissed >= 300) say("saving inside a turn");
        saveAndEnd();
    }
    dismissed++;
    pthread_mutex_unlock(&lock);
    e->eventType = KEYSTROKE;
    e->param1 = dismissed % 4 ? ESCAPE_KEY : ACKNOWLEDGE_KEY;
}

// Shows the screen and sleeps until there is input. Called and left with the lock held.
static void waitForInput(void) {
    while (!queued && !stopping) {
        pthread_mutex_unlock(&lock);
        present();
        pthread_mutex_lock(&lock);
        redraw = false;
        if (queued || stopping) break;
        waiting = true;
        pthread_cond_broadcast(&wake);
        while (!queued && !stopping && !redraw) pthread_cond_wait(&wake, &lock);
    }
}

static void pb_nextEvent(rogueEvent *e, boolean textInput, boolean colorsDance) {
    (void)textInput; (void)colorsDance;
    memset(e, 0, sizeof *e);
    pthread_mutex_lock(&lock);
    if (stopping) { closeGame(e); return; }
    if (!queued && pressAgain) {
        if (isPosInMap(rogue.cursorLoc)) push(KEYSTROKE, pressAgain, 0);
        pressAgain = 0;
    }
    if (!queued && leaveCursor > 0 && !examining && !rogue.cursorMode && isPosInMap(rogue.cursorLoc)) {
        // there is no mouse here: do not leave its cursor (and the description under it) on the map
        leaveCursor--;
        pthread_mutex_unlock(&lock);
        e->eventType = MOUSE_ENTERED_CELL;
        e->param1 = 0;
        e->param2 = GRID_H - 1;
        return;
    }
    if (!queued && textRequest.active && !strncmp(textRequest.prompt, "Save ", 5)) {
        // names of files are not worth typing on a reader: a game keeps the proposed one, a record is only the last one
        push(KEYSTROKE, strncmp(textRequest.prompt, "Save recording", 14) ? RETURN_KEY : ESCAPE_KEY, 0);
    }
    if (!queued && guideIsDue()) push(KEYSTROKE, BROGUE_HELP_KEY, 0);
    static bool lost;
    if (rogue.playbackOOS && !lost) say("the saved game is out of sync at turn %lu", (unsigned long)rogue.playerTurnNumber);
    lost = rogue.playbackOOS;
    if (!queued) {
        if (waitingForTurn && rogue.recording && !rogue.playbackMode && ++inputsSinceFlush >= FLUSH_EVERY) {
            inputsSinceFlush = 0;
            flushBufferToFile();  // an empty battery loses a few moves at most
        }
        waitForInput();
        if (stopping) { closeGame(e); return; }
    }
    e->eventType = queue[0].type;
    e->param1 = queue[0].a;
    e->param2 = queue[0].b;
    queued--;
    memmove(queue, queue + 1, (size_t)queued * sizeof *queue);
    pthread_mutex_unlock(&lock);
}

static boolean pb_pause(short milliseconds, PauseBehavior behavior) {
    (void)milliseconds; (void)behavior;
    static long shownAt;
    pthread_mutex_lock(&lock);
    if (!queued && !stopping && !rogue.gameInProgress && !rogue.playbackMode) {
        waitForInput();  // the title screen only waits in pauses, animating its flames
    }
    const bool interrupt = queued > 0 || stopping;
    pthread_mutex_unlock(&lock);
    if (!interrupt && rogue.playbackMode && nowMs() - shownAt > 1000) {  // progress of loading
        present();
        shownAt = nowMs();
    }
    return interrupt;  // animations are skipped
}

static boolean pb_modifierHeld(int modifier) {
    (void)modifier;
    return false;
}

static void *gameThread(void *unused) {
    (void)unused;
    rogueMain();
    endThread();
    return NULL;
}

static void pb_gameLoop(void) {}

// --- start and end ----------------------------------------------------------------------------

static bool endsWith(const char *s, const char *end) {
    const size_t n = strlen(s), m = strlen(end);
    return n >= m && !strcmp(s + n - m, end);
}

static bool newestSave(char *out, size_t size) {
    DIR *d = opendir(".");
    if (!d) return false;
    time_t best = 0;
    bool found = false;
    for (struct dirent *e; (e = readdir(d));) {
        struct stat st;
        if (!endsWith(e->d_name, GAME_SUFFIX) || stat(e->d_name, &st) || st.st_size == 0) continue;
        if (!found || st.st_mtime > best) {
            found = true;
            best = st.st_mtime;
            snprintf(out, size, "%s", e->d_name);
        }
    }
    closedir(d);
    return found;
}

bool gameStart(const GameOptions *options) {
    opt = *options;
    if (!loadFonts(opt.assets)) { say("fonts missing in %s", opt.assets); return false; }
    if (chdir(opt.saves)) { say("cannot open %s", opt.saves); return false; }
    chooseLanguage();
    const size_t bytes = (size_t)opt.width * (size_t)opt.height;
    frame = calloc(1, bytes);
    work = calloc(1, bytes);
    taken = calloc(1, bytes);
    if (!frame || !work || !taken) return false;

    memset(&currentConsole, 0, sizeof currentConsole);
    currentConsole.gameLoop = pb_gameLoop;
    currentConsole.pauseForMilliseconds = pb_pause;
    currentConsole.nextKeyOrMouseEvent = pb_nextEvent;
    currentConsole.plotChar = pb_plotChar;
    currentConsole.modifierHeld = pb_modifierHeld;

    rogue.nextGame = NG_NEW_GAME;
    rogue.nextGamePath[0] = '\0';
    rogue.nextGameSeed = 0;
    rogue.mode = GAME_MODE_NORMAL;
    rogue.trueColorMode = true;  // no light effects
    if (opt.openFile || newestSave(rogue.nextGamePath, sizeof rogue.nextGamePath)) {
        if (opt.openFile) snprintf(rogue.nextGamePath, sizeof rogue.nextGamePath, "%s", opt.openFile);
        rogue.nextGame = NG_OPEN_GAME;
        say("opening %s", rogue.nextGamePath);
    } else if (opt.seed) {
        rogue.nextGame = NG_NEW_GAME_WITH_SEED;
        rogue.nextGameSeed = opt.seed;
    }

    pthread_condattr_t clock;
    pthread_condattr_init(&clock);
    pthread_condattr_setclock(&clock, CLOCK_MONOTONIC);
    pthread_cond_init(&wake, &clock);
    pthread_attr_t attributes;
    pthread_attr_init(&attributes);
    pthread_attr_setstacksize(&attributes, GAME_STACK);
    started = pthread_create(&thread, &attributes, gameThread, NULL) == 0;
    return started;
}

bool gameWaiting(void) {
    pthread_mutex_lock(&lock);
    const bool w = waiting;
    pthread_mutex_unlock(&lock);
    return w;
}

bool gameWaitDone(int ms) {
    struct timespec until;
    clock_gettime(CLOCK_MONOTONIC, &until);
    until.tv_nsec += ms * 1000000L;
    until.tv_sec += until.tv_nsec / 1000000000L;
    until.tv_nsec %= 1000000000L;
    pthread_mutex_lock(&lock);
    int error = 0;
    while (!waiting && !finished && !error) error = pthread_cond_timedwait(&wake, &lock, &until);
    const bool w = waiting;
    pthread_mutex_unlock(&lock);
    return w;
}

long gameCpuMs(void) {
    clockid_t clock;
    struct timespec t;
    pthread_mutex_lock(&lock);  // the thread is joined only after it has finished
    const bool known = started && !finished && !pthread_getcpuclockid(thread, &clock) && !clock_gettime(clock, &t);
    pthread_mutex_unlock(&lock);
    return known ? t.tv_sec * 1000L + t.tv_nsec / 1000000L : 0;
}

bool gameFinished(void) {
    pthread_mutex_lock(&lock);
    const bool f = finished;
    pthread_mutex_unlock(&lock);
    return f;
}

bool gameStop(int timeoutMs) {
    if (!started) return true;
    struct timespec until;
    clock_gettime(CLOCK_MONOTONIC, &until);
    until.tv_sec += timeoutMs / 1000;
    pthread_mutex_lock(&lock);
    stopping = true;
    pthread_cond_broadcast(&wake);
    int error = 0;
    while (!finished && !error) error = pthread_cond_timedwait(&wake, &lock, &until);
    const bool ended = finished;
    pthread_mutex_unlock(&lock);
    if (ended) pthread_join(thread, NULL);
    return ended;
}
