#include "view.h"
#include "lang.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define STB_TRUETYPE_IMPLEMENTATION
#define STBTT_STATIC
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wunused-function"
#include "../third_party/stb_truetype.h"
#pragma GCC diagnostic pop

enum { COLUMNS = 27, WHITE = 255, BLACK = 0, UNKNOWN_SHADE = 150, WALL_SHADE = 60, WATER_SHADE = 180, CHASM_SHADE = 100 };

static int clampInt(int v, int lo, int hi) { return v < lo ? lo : v > hi ? hi : v; }

// --- layout -----------------------------------------------------------------------------------

bool windowBounds(const Screen *s, Rect *out) {
    int x0 = GRID_W, y0 = GRID_H, x1 = -1, y1 = -1;
    for (int y = MAP_Y; y < MAP_Y + MAP_H; y++) {
        for (int x = 0; x < GRID_W; x++) {
            if (!s->cells[y][x].window) continue;
            if (x < x0) x0 = x;
            if (x > x1) x1 = x;
            if (y < y0) y0 = y;
            if (y > y1) y1 = y;
        }
    }
    if (x1 < 0) return false;
    while (y0 > 0 && s->cells[y0 - 1][x0].window) y0--;  // a window may reach over the messages
    while (y1 < GRID_H - 1 && s->cells[y1 + 1][x0].window) y1++;
    *out = (Rect){x0, y0, x1 - x0 + 1, y1 - y0 + 1};
    return true;
}

static bool asksToContinue(const Screen *s) {
    char text[1024];
    messageText(s, text, sizeof text);
    return strstr(text, "--MORE--") != NULL;
}

static bool buttonAt(const Layout *l, const GridButton *b, int dy) {
    for (int i = 0; i < l->gridButtonCount; i++) {
        const GridButton *o = &l->gridButtons[i];
        if (o->y == b->y + dy && o->x < b->x + b->w && b->x < o->x + o->w) return true;
    }
    return false;
}

// The rows of a list: buttons are the highest, lines without letters are only gaps.
static int rowWeight(const Screen *s, const Layout *l, int y) {
    for (int i = 0; i < l->gridButtonCount; i++) if (l->gridButtons[i].y == y) return 10;
    for (int x = l->shown.x; x < l->shown.x + l->shown.w; x++) {
        const Cell *c = &s->cells[y][x];
        if (c->window && !c->blank && c->ch > ' ' && c->ch != '-') return 9;
    }
    return 4;
}

static void placeRows(const Screen *s, Layout *l) {
    int sum = 0;
    for (int j = 0; j < l->shown.h; j++) {
        l->rowTop[j] = sum;
        sum += l->list ? l->cellH * rowWeight(s, l, l->shown.y + j) / 10 : l->cellH;
    }
    l->rowTop[l->shown.h] = sum;
}

Rect buttonFrame(const Layout *l, int i) {
    const GridButton *b = &l->gridButtons[i];
    const int row = b->y - l->shown.y, top = l->originY + l->rowTop[row], bottom = l->originY + l->rowTop[row + 1];
    const int gap = l->width / 350 + 1, grow = l->list ? -gap : l->cellH / 4;
    int x0 = l->originX + (b->x - l->shown.x) * l->cellW - l->cellW / 4, x1 = x0 + b->w * l->cellW + l->cellW / 2;
    x0 = clampInt(x0, l->originX + 2 * gap, x1);
    x1 = clampInt(x1, x0, l->originX + l->shown.w * l->cellW - 2 * gap);
    const int y0 = clampInt(top - grow, l->originY + gap, bottom);
    const int y1 = clampInt(bottom + grow, y0, l->originY + l->rowTop[l->shown.h] - gap);
    return (Rect){x0, y0, x1 - x0, y1 - y0};
}

void layoutScreen(const Screen *s, int width, int height, Layout *l) {
    memset(l, 0, sizeof *l);
    l->width = width;
    l->height = height;
    const int buttonsH = height * 15 / 100, statusH = height * 7 / 100, messagesH = height * 10 / 100;
    l->messages = (Rect){0, 0, width, messagesH};
    l->map = (Rect){0, messagesH, width, height - messagesH - statusH - buttonsH};
    l->status = (Rect){0, l->map.y + l->map.h, width, statusH};
    l->buttons = (Rect){0, height - buttonsH, width, buttonsH};

    l->more = asksToContinue(s);
    l->question = s->question;

    Rect win;
    if (windowBounds(s, &win)) {
        l->window = true;
        l->shown = win;
        l->cellW = clampInt(width / win.w, 1, width / 40);
        for (int i = 0; i < s->gridButtonCount; i++) {
            const GridButton *b = &s->gridButtons[i];
            if (b->y < win.y || b->y >= win.y + win.h || b->x < win.x || b->x >= win.x + win.w) continue;
            if (!s->cells[b->y][b->x + b->w / 2].window) continue;  // of a window below
            GridButton *to = &l->gridButtons[l->gridButtonCount++];
            *to = *b;
            if (to->x + to->w > win.x + win.w) to->w = win.x + win.w - to->x;
            l->list = l->list || buttonAt(l, to, -1) || buttonAt(l, to, 1);
        }
        int weights = win.h * 10;
        if (l->list) {
            weights = 0;
            for (int y = win.y; y < win.y + win.h; y++) weights += rowWeight(s, l, y);
        }
        l->cellH = clampInt(l->cellW * (l->list ? 27 : 21) / 10, 1, l->map.h * 10 / weights);  // a list gets room for its frames
    } else if (s->wholeMap) {
        l->shown = (Rect){MAP_X, MAP_Y, MAP_W, MAP_H};
        l->cellW = width / MAP_W;
        l->cellH = clampInt(l->cellW * 21 / 10, 1, l->map.h / MAP_H);
    } else {
        l->cellW = width / COLUMNS;
        l->cellH = l->cellW * 115 / 100;
        const int w = clampInt(width / l->cellW, 1, MAP_W), h = clampInt(l->map.h / l->cellH, 1, MAP_H);
        l->shown = (Rect){MAP_X + clampInt(s->playerX - w / 2, 0, MAP_W - w),
                          MAP_Y + clampInt(s->playerY - h / 2, 0, MAP_H - h), w, h};
    }
    l->originX = l->map.x + (l->map.w - l->shown.w * l->cellW) / 2;
    placeRows(s, l);
    l->originY = l->map.y + (l->map.h - l->rowTop[l->shown.h]) / 2;
}

Tap tapAt(const Layout *l, int px, int py) {
    Tap t = {TAP_NOTHING, 0, 0, BUTTON_NONE};
    if (px < 0 || py < 0 || px >= l->width || py >= l->height) return t;
    if (l->more) {
        t.kind = TAP_OUTSIDE;
        return t;
    }
    if (py >= l->buttons.y) {
        const int col = clampInt(px * BUTTON_COLUMNS / l->width, 0, BUTTON_COLUMNS - 1), row = clampInt((py - l->buttons.y) * 2 / l->buttons.h, 0, 1);
        const bool single = l->window || l->question;  // then the bar is one button that closes or cancels
        t.kind = single ? TAP_OUTSIDE : TAP_BUTTON;
        t.button = single ? BUTTON_NONE : (Button)(row * BUTTON_COLUMNS + col);
        return t;
    }
    for (int i = 0; i < l->gridButtonCount; i++) {
        const Rect r = buttonFrame(l, i);
        if (px < r.x || py < r.y || px >= r.x + r.w || py >= r.y + r.h) continue;
        t.kind = TAP_CELL;
        t.x = l->gridButtons[i].x + l->gridButtons[i].w / 2;
        t.y = l->gridButtons[i].y;
        return t;
    }
    const int dx = px - l->originX, dy = py - l->originY;
    if (dx >= 0 && dy >= 0 && dx < l->shown.w * l->cellW && dy < l->rowTop[l->shown.h]) {
        int row = 0;
        while (dy >= l->rowTop[row + 1]) row++;
        t.kind = TAP_CELL;
        t.x = l->shown.x + dx / l->cellW;
        t.y = l->shown.y + row;
    } else if (l->window) {
        t.kind = TAP_OUTSIDE;
    }
    return t;
}

uint8_t paperShade(const uint8_t b[3]) {
    int hi = b[0], lo = b[0];
    for (int i = 1; i < 3; i++) {
        if (b[i] > hi) hi = b[i];
        if (b[i] < lo) lo = b[i];
    }
    // colour (water, gas, fire) darkens the paper, plain light does not; four steps, so that
    // small changes of light do not redraw the display
    const int step = clampInt((hi - lo) / 12, 0, 3);
    return (uint8_t)(WHITE - step * 17);
}

// --- text -------------------------------------------------------------------------------------

static int putUtf8(uint32_t c, char *out) {
    if (c < 0x80) { out[0] = (char)c; return 1; }
    if (c < 0x800) { out[0] = (char)(0xC0 | c >> 6); out[1] = (char)(0x80 | (c & 63)); return 2; }
    if (c < 0x10000) {
        out[0] = (char)(0xE0 | c >> 12); out[1] = (char)(0x80 | (c >> 6 & 63)); out[2] = (char)(0x80 | (c & 63));
        return 3;
    }
    out[0] = (char)(0xF0 | c >> 18); out[1] = (char)(0x80 | (c >> 12 & 63));
    out[2] = (char)(0x80 | (c >> 6 & 63)); out[3] = (char)(0x80 | (c & 63));
    return 4;
}

static uint32_t nextUtf8(const char **s) {
    const unsigned char *p = (const unsigned char *)*s;
    uint32_t c = *p++;
    int more = c >= 0xF0 ? 3 : c >= 0xE0 ? 2 : c >= 0xC0 ? 1 : 0;
    if (more) c &= 0x3F >> more;
    while (more-- && (*p & 0xC0) == 0x80) c = c << 6 | (*p++ & 63);
    *s = (const char *)p;
    return c;
}

void messageText(const Screen *s, char *out, int size) {
    int n = 0;
    out[0] = 0;
    for (int y = 0; y < MAP_Y; y++)  // a tall window has drawn over the messages
        for (int x = MAP_X; x < GRID_W; x++)
            if (s->cells[y][x].window && !s->cells[y][x].blank) return;
    for (int y = 0; y < MAP_Y; y++) {
        bool pendingSpace = n > 0;
        for (int x = MAP_X; x < GRID_W; x++) {
            const uint32_t c = s->cells[y][x].ch;
            if (c == ' ' || c == 0) { pendingSpace = n > 0; continue; }
            if (n + 6 > size) { out[n] = 0; return; }
            if (pendingSpace) out[n++] = ' ';
            pendingSpace = false;
            n += putUtf8(c, out + n);
        }
    }
    out[n] = 0;
}

bool changedArea(const uint8_t *a, const uint8_t *b, int width, int height, Rect *out) {
    int x0 = width, x1 = -1, y0 = -1, y1 = -1;
    for (int y = 0; y < height; y++) {
        const uint8_t *p = a + y * width, *q = b + y * width;
        if (!memcmp(p, q, (size_t)width)) continue;
        if (y0 < 0) y0 = y;
        y1 = y;
        int l = 0, r = width - 1;
        while (p[l] == q[l]) l++;
        while (p[r] == q[r]) r--;
        if (l < x0) x0 = l;
        if (r > x1) x1 = r;
    }
    if (y0 < 0) return false;
    *out = (Rect){x0, y0, x1 - x0 + 1, y1 - y0 + 1};
    return true;
}

// --- drawing ----------------------------------------------------------------------------------

typedef struct { uint32_t ch; int size, bold, w, h, dx, dy; uint8_t *bits; } Glyph;
enum { GLYPH_SLOTS = 2048 };
static Glyph glyphs[GLYPH_SLOTS];
static stbtt_fontinfo fonts[2];
static uint8_t *canvas;
static int canvasW, canvasH;

static uint8_t *readAll(const char *path) {
    FILE *f = fopen(path, "rb");
    if (!f) return NULL;
    fseek(f, 0, SEEK_END);
    const long n = ftell(f);
    rewind(f);
    uint8_t *data = n > 0 ? malloc((size_t)n) : NULL;
    if (data && fread(data, 1, (size_t)n, f) != (size_t)n) { free(data); data = NULL; }
    fclose(f);
    return data;
}

bool loadFonts(const char *directory) {
    static const char *const names[2] = {"DejaVuSansMono.ttf", "DejaVuSansMono-Bold.ttf"};
    for (int i = 0; i < 2; i++) {
        char path[512];
        snprintf(path, sizeof path, "%s/%s", directory, names[i]);
        uint8_t *data = readAll(path);
        if (!data || !stbtt_InitFont(&fonts[i], data, 0)) return false;
    }
    return true;
}

static const Glyph *glyph(uint32_t ch, int size, int bold) {
    unsigned slot = (ch * 31u + (unsigned)size * 7919u + (unsigned)bold) % GLYPH_SLOTS;
    for (int tries = 0; tries < GLYPH_SLOTS; tries++, slot = (slot + 1) % GLYPH_SLOTS) {
        Glyph *g = &glyphs[slot];
        if (g->size == size && g->ch == ch && g->bold == bold) return g;
        if (g->size) continue;
        const int font = bold && stbtt_FindGlyphIndex(&fonts[1], (int)ch) ? 1 : 0;
        const float scale = stbtt_ScaleForMappingEmToPixels(&fonts[font], (float)size);
        g->bits = stbtt_GetCodepointBitmap(&fonts[font], scale, scale, (int)ch, &g->w, &g->h, &g->dx, &g->dy);
        g->ch = ch;
        g->size = size;
        g->bold = bold;
        return g;
    }
    return NULL;
}

static void fill(int x, int y, int w, int h, int shade) {
    const int x1 = clampInt(x + w, 0, canvasW), y1 = clampInt(y + h, 0, canvasH);
    x = clampInt(x, 0, canvasW);
    for (y = clampInt(y, 0, canvasH); y < y1; y++)
        if (x1 > x) memset(canvas + y * canvasW + x, shade, (size_t)(x1 - x));
}

static void roundBox(int x, int y, int w, int h, int radius, int shade) {
    for (int j = 0; j < h; j++) {
        const int d = j < radius ? radius - j : j >= h - radius ? j - (h - 1 - radius) : 0;
        int in = 0;
        while (d && in < radius && (radius - in) * (radius - in) + d * d > radius * radius + radius) in++;
        fill(x + in, y + j, w - 2 * in, 1, shade);
    }
}

// Everything that can be pressed looks like this and nothing else does: a round frame with a thick lower edge.
static void drawFrame(Rect r, int shade) {
    const int line = canvasW / 400 + 1, radius = r.h / 4 < canvasW / 70 ? r.h / 4 : canvasW / 70;
    roundBox(r.x, r.y, r.w, r.h, radius, BLACK);
    roundBox(r.x + line, r.y + line, r.w - 2 * line, r.h - 3 * line, radius > line ? radius - line : 0, shade);
}

static int advance(int size) { return size * 602 / 1000; }

static void drawGlyph(uint32_t ch, int x, int baseline, int size, int bold, int ink) {
    const Glyph *g = glyph(ch, size, bold);
    if (!g || !g->bits) return;
    for (int j = 0; j < g->h; j++) {
        const int py = baseline + g->dy + j;
        if (py < 0 || py >= canvasH) continue;
        for (int i = 0; i < g->w; i++) {
            const int px = x + g->dx + i;
            if (px < 0 || px >= canvasW) continue;
            uint8_t *p = canvas + py * canvasW + px;
            const int a = g->bits[j * g->w + i];
            *p = (uint8_t)((*p * (255 - a) + ink * a) / 255);
        }
    }
}

static void drawInCell(uint32_t ch, int x, int y, int w, int h, int size, int bold, int ink) {
    drawGlyph(ch, x + (w - advance(size)) / 2, y + h / 2 + size * 36 / 100, size, bold, ink);
}

static void drawLine(const char *text, const char *end, int x, int baseline, int size, int bold, int ink) {
    while (text < end && *text) {
        drawGlyph(nextUtf8(&text), x, baseline, size, bold, ink);
        x += advance(size);
    }
}

static int textLength(const char *s) {
    int n = 0;
    while (*s) { nextUtf8(&s); n++; }
    return n;
}

// Words wrapped to the width; the last lines win when there are too many.
static void drawWrapped(const char *text, Rect r, int size, int bold) {
    const int perLine = (r.w - size) / advance(size), lineH = size * 125 / 100, maxLines = r.h / lineH;
    const char *starts[32], *ends[32];
    int lines = 0;
    while (*text && lines < 32) {
        const char *p = text, *lastSpace = NULL;
        int n = 0;
        while (*p && n < perLine) {
            if (*p == ' ') lastSpace = p;
            nextUtf8(&p);
            n++;
        }
        const char *end = !*p || *p == ' ' ? p : lastSpace ? lastSpace : p;
        starts[lines] = text;
        ends[lines++] = end;
        text = end;
        while (*text == ' ') text++;
    }
    const int first = lines > maxLines ? lines - maxLines : 0;
    for (int i = first; i < lines; i++)
        drawLine(starts[i], ends[i], r.x + size / 2, r.y + (i - first) * lineH + size, size, bold, BLACK);
}

static int brightness(const uint8_t c[3]) { return (c[0] * 30 + c[1] * 59 + c[2] * 11) / 100; }

static void drawMapCell(const Cell *c, int x, int y, int w, int h) {
    const int size = h * 92 / 100 < w * 166 / 100 ? h * 92 / 100 : w * 166 / 100;
    const int paper = paperShade(c->back);
    switch ((CellKind)c->kind) {
        case KIND_EMPTY:
            fill(x, y, w, h, UNKNOWN_SHADE);
            break;
        case KIND_WALL:
            fill(x, y, w, h, WALL_SHADE);
            break;
        case KIND_FLOOR:
            fill(x, y, w, h, paper);
            if (c->ch && c->ch != ' ') fill(x + w / 2 - w / 20, y + h / 2 - w / 20, w / 10 + 1, w / 10 + 1, 120);
            break;
        // What kills must not look like the rest of the floor without colours: lava and fire are white on
        // black, a chasm is dark with light dots, a trap has a frame.
        case KIND_LIQUID:
            fill(x, y, w, h, c->deadly ? BLACK : WATER_SHADE);
            drawInCell(c->deadly ? 0x2248 : c->ch, x, y, w, h, size, c->deadly, c->deadly ? WHITE : BLACK);
            break;
        case KIND_FIRE:
            fill(x, y, w, h, BLACK);
            drawInCell(c->ch, x, y, w, h, size, 1, WHITE);
            break;
        case KIND_CHASM:
            fill(x, y, w, h, CHASM_SHADE);
            for (int i = 0; i < 4; i++)
                fill(x + w * (1 + i % 2 * 2) / 4 - w / 14, y + h * (1 + i / 2 * 2) / 4 - w / 14, w / 7 + 1, w / 7 + 1, WHITE);
            break;
        case KIND_TRAP: {
            const int line = w / 13 + 1;
            fill(x, y, w, h, BLACK);
            fill(x + line, y + line, w - 2 * line, h - 2 * line, WHITE);
            drawInCell(c->ch, x, y, w, h, size, 1, BLACK);
            break;
        }
        case KIND_TERRAIN:
            fill(x, y, w, h, paper);
            drawInCell(c->ch, x, y, w, h, size, 0, 50);
            break;
        case KIND_ITEM:
        case KIND_CREATURE:
            fill(x, y, w, h, paper);
            drawInCell(c->ch, x, y, w, h, size, 1, BLACK);
            break;
        case KIND_PLAYER:
            fill(x, y, w, h, BLACK);
            drawInCell(c->ch, x, y, w, h, size, 1, WHITE);
            break;
    }
}

// Slanted lines over the cell; they continue from one cell to the next.
static void drawGas(int x, int y, int w, int h) {
    const int step = w / 3 > 3 ? w / 3 : 3, line = step / 5 + 1;
    for (int j = y < 0 ? 0 : y; j < y + h && j < canvasH; j++)
        for (int i = x < 0 ? 0 : x; i < x + w && i < canvasW; i++)
            if ((i + j) % step < line) canvas[j * canvasW + i] = canvas[j * canvasW + i] < 128 ? 200 : 60;
}

static void drawWindow(const Screen *s, const Layout *l) {
    const int highest = l->cellH * (l->list ? 64 : 80) / 100;  // a frame needs its room too
    const int size = l->cellW * 166 / 100 < highest ? l->cellW * 166 / 100 : highest;
    const int left = l->list ? l->cellW * 6 / 10 : 0;          // texts of a list begin with spaces, but reach the right edge
    const int w = l->shown.w * l->cellW, h = l->rowTop[l->shown.h];
    fill(l->originX - 4, l->originY - 4, w + 8, h + 8, BLACK);
    fill(l->originX, l->originY, w, h, WHITE);
    for (int i = 0; i < l->gridButtonCount; i++) drawFrame(buttonFrame(l, i), WHITE);
    for (int j = 0; j < l->shown.h; j++) {
        for (int i = 0; i < l->shown.w; i++) {
            const Cell *c = &s->cells[l->shown.y + j][l->shown.x + i];
            if (!c->window) continue;
            bool button = false;
            for (int k = 0; !button && k < l->gridButtonCount; k++) {
                const GridButton *b = &l->gridButtons[k];
                button = b->y == l->shown.y + j && l->shown.x + i >= b->x && l->shown.x + i < b->x + b->w;
            }
            const int x = l->originX + i * l->cellW, y = l->originY + l->rowTop[j], rowH = l->rowTop[j + 1] - l->rowTop[j];
            if (l->list && rowH * 2 < l->cellH) continue;  // only a gap
            // a highlighted line; at the edge it would be only the light of the map
            const bool edge = !i || !j || i == l->shown.w - 1 || j == l->shown.h - 1;
            if (!edge && !button && brightness(c->back) > 12) fill(x, y, l->cellW, rowH, 215);
            // the explained signs of the map; texts are KIND_TERRAIN
            if (!c->blank && (c->kind == KIND_WALL || (c->kind >= KIND_LIQUID && c->kind <= KIND_TRAP) || c->kind == KIND_PLAYER))
                drawMapCell(c, x, y, l->cellW, rowH);
            else if (!c->blank && c->ch && c->ch != ' ')
                drawInCell(c->ch, x - left, y, l->cellW, rowH, size, button, !button && brightness(c->fore) < 30 ? 110 : BLACK);
        }
    }
}

static void drawButtons(const Screen *s, const Layout *l) {
    static const char *const names[BUTTON_COUNT] = {"Explore", "Rest", "Search", "Stairs", "Pack", "Throw", "Map", "Menu"};
    const Rect b = l->buttons;
    const int size = b.h / 6 < b.w / 34 ? b.h / 6 : b.w / 34;
    const int gap = b.w / 130;
    fill(b.x, b.y, b.w, 3, BLACK);
    if (l->window || l->more || l->question) {
        const char *name = tr(l->more ? "Continue" : l->window ? "Close" : "Cancel");
        drawFrame((Rect){b.x + b.w / 5, b.y + b.h / 5, b.w * 3 / 5, b.h * 3 / 5}, WHITE);
        drawLine(name, name + strlen(name), b.x + (b.w - textLength(name) * advance(size)) / 2, b.y + b.h / 2 + size / 3, size, 1, BLACK);
        return;
    }
    for (int i = 0; i < BUTTON_COUNT; i++) {
        const char *name = i == BUTTON_MAP && s->wholeMap ? "Zoom in" : names[i];
        name = tr(name);
        const int w = b.w / BUTTON_COLUMNS, h = (b.h - gap) / 2, x = b.x + i % BUTTON_COLUMNS * w, y = b.y + gap + i / BUTTON_COLUMNS * h;
        drawFrame((Rect){x + gap / 2, y + gap / 2, w - gap, h - gap}, WHITE);
        const int fits = (w - 2 * gap) / textLength(name) * 1000 / 602, letters = size < fits ? size : fits;
        drawLine(name, name + strlen(name), x + (w - textLength(name) * advance(letters)) / 2, y + h / 2 + letters / 3, letters, 1, BLACK);
    }
}

void drawScreen(const Screen *s, const Layout *l, uint8_t *pixels) {
    canvas = pixels;
    canvasW = l->width;
    canvasH = l->height;
    fill(0, 0, canvasW, canvasH, WHITE);

    char text[1024];
    messageText(s, text, sizeof text);
    char *more = strstr(text, "--MORE--");
    if (more) *more = 0;  // the bar says it
    drawWrapped(text, l->messages, l->messages.h * 100 / 400, 0);
    fill(l->map.x, l->map.y - 3, l->map.w, 3, BLACK);

    if (l->window) {
        drawWindow(s, l);
    } else {
        fill(l->map.x, l->map.y, l->map.w, l->map.h, UNKNOWN_SHADE);
        for (int j = 0; j < l->shown.h; j++) {
            for (int i = 0; i < l->shown.w; i++) {
                const Cell *c = &s->cells[l->shown.y + j][l->shown.x + i];
                const int x = l->originX + i * l->cellW, y = l->originY + j * l->cellH;
                drawMapCell(c, x, y, l->cellW, l->cellH);
                if (c->gas) drawGas(x, y, l->cellW, l->cellH);
            }
        }
    }

    fill(l->status.x, l->status.y, l->status.w, 3, BLACK);
    const int size = l->status.h * 36 / 100;
    for (int i = 0; i < 2; i++)
        drawLine(s->status[i], s->status[i] + strlen(s->status[i]), size / 2, l->status.y + size * 11 / 10 + i * size * 12 / 10 + 4,
                 size, i == 0, BLACK);
    drawButtons(s, l);
}
