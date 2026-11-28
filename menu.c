#include "menu.h"
#include "game.h"
#include "level.h"
#include "sprite.h"
#include "render.h"
#include "sound.h"
#include <mmsystem.h>
#include <string.h>

/* front end screens: main menu, level code, preview and postview */

#define MW 640
#define MH 350
#define BG_W 320
#define BG_H 104
#define REEL_X 48
#define REEL_Y (MH - 16)
#define REEL_W (34 * 16)
#define REEL_FRAME_MS 32
#define REEL_PAUSE_MS 1000
#define BLINK_MS 240
#define CODE_X ((MW - 10 * 16) / 2)
#define CODE_Y0 120
#define CODE_Y1 152
#define CODE_Y2 184
#define PROGRAM_Y 272
#define PREVIEW_X 120
#define PREVIEW_Y 20
#define PREVIEW_W 400
#define PREVIEW_H 40
#define MAX_LINE 64

#define BOX_W 120
#define BOX_H 61
#define BOX_PLAY   0
#define BOX_CODE   1
#define BOX_MUSIC  2
#define BOX_RATING 3
#define BOX_EXIT   4
#define BOX_NAV    5
#define BOX_COUNT  6

#define CODE_TYPING  0
#define CODE_VALID   1
#define CODE_INVALID 2

static const int boxPos[BOX_COUNT][2] = {
    { 72, 120 }, { 200, 120 }, { 328, 120 }, { 456, 120 },
    { 200, 196 }, { 328, 196 }
};

static const int boxImage[BOX_COUNT] = {
    MIMG_PLAY, MIMG_CODE, MIMG_MUSIC, MIMG_RATING, MIMG_EXIT, MIMG_NAV
};

static const int ratingImage[NUM_RATINGS] = {
    MIMG_FUN, MIMG_TRICKY, MIMG_TAXING, MIMG_MAYHEM
};

/* DOS main menu palette, 8 bit values */
static const BYTE menuPal[16][3] = {
    {   0,   0,   0 }, { 128,  64,  32 }, {  96,  48,  32 }, {  48,   0,  16 },
    {  32,   8, 124 }, {  64,  44, 144 }, { 104,  88, 164 }, { 152, 140, 188 },
    {   0,  80,   0 }, {   0,  96,  16 }, {   0, 112,  32 }, {   0, 128,  64 },
    { 208, 208, 208 }, { 176, 176,   0 }, {  64,  80, 176 }, { 224, 128, 144 }
};

static const char *programText =
    "Lemmings for Windows NT\n"
    "Based on Lemmix by Eric Langedijk";

static const char *credits[] = {
    "Lemmings for Windows NT",
    "Thanks to...",
    "DMA Design for the original game",
    "Eric Langedijk for Lemmix",
    "ccexplore for game-mechanics",
    "Original credits...",
    "Lemmings By DMA Design",
    "Programming By Russell Kay",
    "Animation By Gary Timmons",
    "Graphics By Scott Johnston",
    "Music By Brian Johnston & Tim Wright",
    "PC Music By Tony Williams",
    "Copyright 1991 Psygnosis Ltd."
};
#define NUM_CREDITS (sizeof(credits) / sizeof(credits[0]))

static const char *resultText[9] = {
    "ROCK BOTTOM! I hope for your sake\nthat you nuked that level.",
    "Better rethink your strategy before\nyou try this level again!",
    "A little more practice on this level\nis definitely recommended.",
    "You got pretty close that time.\nNow try again for that few % extra.",
    "OH NO, So near and yet so far (teehee)\nMaybe this time.....",
    "RIGHT ON. You can't get much closer\nthan that. Let's try the next...",
    "That level seemed no problem to you on\nthat attempt. Onto the next....",
    "You totally stormed that level!\nLet's see if you can storm the next...",
    "Superb! You rescued every lemmings on\nthat level. Can you do it again...."
};

static const char *congratsText =
    "\n\nCongratulations!\n\n\n\n\n"
    "Everybody here at DMA Design salutes you\n"
    "as a MASTER Lemmings player. Not many\n"
    "people will complete the Mayhem levels,\n"
    "you are definitely one of the elite\n\n\n\n\n\n"
    "Now hold your breath for the data disk";

static const char vowels[5] = { 'A', 'E', 'I', 'O', 'U' };
static const char consonants[20] = {
    'B', 'C', 'D', 'F', 'G', 'H', 'J', 'K', 'L', 'M', 'N', 'P', 'R', 'S',
    'T', 'V', 'W', 'X', 'Y', 'Z'
};

static HWND hwndMain;
static int screen;
static int quit;
static int dirty;
static int rating;
static int levelNum;
static int reached[NUM_RATINGS];
static Level level;
static char iniPath[MAX_PATH];
static char text[1024];

static int creditIndex;
static int textX;
static int textPauseX;
static int textGoneX;
static int reelShift;
static int workerFrame;
static int pausing;
static int pausingDone;
static int userPausing;
static DWORD reelTime;

static char codeBuf[11];
static int codePos;
static int codeState;
static int codeBlink;
static DWORD blinkTime;

static int postSuccess;
static int postCongrats;
static int nextRating;
static int nextLevel;

static unsigned long codeSeed;

/* ------------------------------------------------------------------ */
/* drawing helpers, coordinates are 640x350 menu pixels               */

static BYTE *menuBuffer(int dummy) {
    return renderGetBuffer(0) + MENU_Y * MW;
}

static int clearScreen(BYTE color) {
    memset(renderGetBuffer(0), color, SCREEN_W * SCREEN_H);
    return 1;
}

static int tileStrip(int originY, int y0, int y1) {
    Image *bg;
    BYTE *buf;
    BYTE *src;
    int x;
    int y;

    bg = spriteGetImage(MIMG_BACKGROUND);
    if (!bg->pixels)
        return 0;
    buf = menuBuffer(0);
    if (y0 < originY)
        y0 = originY;
    if (y1 > MH)
        y1 = MH;
    for (y = y0; y < y1; y++) {
        src = bg->pixels + ((y - originY) % BG_H) * BG_W;
        for (x = 0; x < MW; x++)
            buf[y * MW + x] = (BYTE)(PAL_MENU + src[x % BG_W]);
    }
    return 1;
}

static int drawGlyph(BYTE *src, int w, int h, int x, int y, int clipX0,
                     int clipX1) {
    BYTE *buf;
    int px;
    int py;
    int dx;
    int dy;
    BYTE c;

    if (!src)
        return 0;
    buf = menuBuffer(0);
    for (py = 0; py < h; py++) {
        dy = y + py;
        if (dy < 0 || dy >= MH)
            continue;
        for (px = 0; px < w; px++) {
            dx = x + px;
            if (dx < clipX0 || dx >= clipX1)
                continue;
            c = src[py * w + px];
            if (c)
                buf[dy * MW + dx] = (BYTE)(PAL_MENU + c);
        }
    }
    return 1;
}

static int drawImage(int id, int x, int y) {
    Image *img;

    img = spriteGetImage(id);
    return drawGlyph(img->pixels, img->width, img->height, x, y, 0, MW);
}

static int drawText(const char *s, int x, int y, int clipX0, int clipX1) {
    int cx;

    cx = x;
    for (; *s; s++) {
        switch (*s) {
        case '\n':
            y += 16;
            cx = x;
            continue;
        case ' ':
            cx += 16;
            continue;
        }
        drawGlyph(spriteGetPurpleChar(*s), 16, 16, cx, y, clipX0, clipX1);
        cx += 16;
    }
    return 1;
}

static int drawTextCentered(const char *s, int y) {
    char line[MAX_LINE];
    int n;

    while (*s) {
        n = 0;
        while (s[n] && s[n] != '\n')
            n++;
        if (n > 0) {
            if (n >= MAX_LINE)
                n = MAX_LINE - 1;
            memcpy(line, s, n);
            line[n] = 0;
            drawText(line, (MW - 16 * lstrlen(line)) / 2, y, 0, MW);
        }
        s += n;
        if (*s == '\n')
            s++;
        y += 16;
    }
    return 1;
}

static int countLines(const char *s) {
    int n;

    n = 0;
    for (; *s; s++)
        if (*s == '\n')
            n++;
    return n;
}

/* ------------------------------------------------------------------ */
/* progress file and level codes                                      */

static int iniInit(int dummy) {
    int n;

    n = (int)GetModuleFileName(NULL, iniPath, MAX_PATH - 8);
    if (n <= 0) {
        lstrcpy(iniPath, "lemmings.ini");
        return 0;
    }
    while (n > 0 && iniPath[n - 1] != '.' && iniPath[n - 1] != '\\')
        n--;
    if (n > 0 && iniPath[n - 1] == '.')
        n--;
    else
        n = lstrlen(iniPath);
    lstrcpy(iniPath + n, ".ini");
    return 1;
}

static int loadProgress(int dummy) {
    int i;
    char key[16];

    for (i = 0; i < NUM_RATINGS; i++) {
        wsprintf(key, "Level%d", i);
        reached[i] = GetPrivateProfileInt("Lemmings", key, 0, iniPath);
        if (reached[i] < 0 || reached[i] >= LEVELS_PER_RATING)
            reached[i] = 0;
    }
    rating = GetPrivateProfileInt("Lemmings", "Rating", 0, iniPath);
    if (rating < 0 || rating >= NUM_RATINGS)
        rating = 0;
    levelNum = reached[rating];
    soundSetEnabled(GetPrivateProfileInt("Lemmings", "Sound", 1, iniPath));
    return 1;
}

static int writeInt(const char *key, int value) {
    char tmp[16];

    wsprintf(tmp, "%d", value);
    return WritePrivateProfileString("Lemmings", key, tmp, iniPath);
}

static int saveProgress(int dummy) {
    int i;
    char key[16];

    for (i = 0; i < NUM_RATINGS; i++) {
        wsprintf(key, "Level%d", i);
        writeInt(key, reached[i]);
    }
    writeInt("Rating", rating);
    writeInt("Sound", soundIsEnabled(0));
    return 1;
}

static int markReached(int r, int l) {
    if (r < 0 || r >= NUM_RATINGS || l < 0 || l >= LEVELS_PER_RATING)
        return 0;
    if (l > reached[r])
        reached[r] = l;
    return saveProgress(0);
}

/* the Lemmix random generator: high 32 bits of range * seed */
static int lemRandom(int range) {
    unsigned long hi;
    unsigned long lo;

    codeSeed = (codeSeed * 0x08088405UL + 1UL) & 0xFFFFFFFFUL;
    hi = (codeSeed >> 16) & 0xFFFFUL;
    lo = codeSeed & 0xFFFFUL;
    return (int)(((unsigned long)range * hi +
                  (((unsigned long)range * lo) >> 16)) >> 16);
}

/* codes are the same as in Lemmix for the original game */
static int genCode(int r, int l, char *out) {
    int i;
    int cons;

    codeSeed = 10000UL + (unsigned long)(r + 1) * 100UL + (unsigned long)(l + 1);
    cons = lemRandom(2);
    for (i = 0; i < 10; i++) {
        lemRandom(26);
        if (cons)
            out[i] = consonants[lemRandom(20)];
        else
            out[i] = vowels[lemRandom(5)];
        cons = !cons;
    }
    out[10] = 0;
    return 1;
}

static int findCode(const char *code, int *r, int *l) {
    char tmp[11];

    for (*r = 0; *r < NUM_RATINGS; (*r)++) {
        for (*l = 0; *l < LEVELS_PER_RATING; (*l)++) {
            genCode(*r, *l, tmp);
            if (strcmp(tmp, code) == 0)
                return 1;
        }
    }
    return 0;
}

/* ------------------------------------------------------------------ */
/* main menu                                                          */

static int drawWorkers(int dummy) {
    drawGlyph(spriteGetScroller(0, workerFrame), 48, 16, 0, REEL_Y, 0, MW);
    drawGlyph(spriteGetScroller(1, workerFrame), 48, 16, MW - 48, REEL_Y, 0, MW);
    return 1;
}

static int drawReel(int dummy) {
    Image *reel;
    BYTE *buf;
    BYTE *row;
    int x;
    int y;

    reel = spriteGetImage(MIMG_REEL);
    if (!reel->pixels)
        return 0;
    tileStrip(0, REEL_Y, MH);
    buf = menuBuffer(0);
    for (y = 0; y < 16; y++) {
        row = buf + (REEL_Y + y) * MW + REEL_X;
        for (x = 0; x < REEL_W; x++)
            row[x] = (BYTE)(PAL_MENU + reel->pixels[y * 16 + ((x - reelShift) & 15)]);
    }
    drawText(credits[creditIndex], REEL_X + textX, REEL_Y, REEL_X,
             REEL_X + REEL_W);
    return drawWorkers(0);
}

static int nextCredit(int dummy) {
    int size;

    creditIndex++;
    if (creditIndex >= (int)NUM_CREDITS)
        creditIndex = 0;
    textX = 33 * 16;
    pausing = 0;
    pausingDone = 0;
    size = lstrlen(credits[creditIndex]) * 16;
    textPauseX = (REEL_W - size) / 2;
    textGoneX = -size;
    return 1;
}

static int reelTick(DWORD now) {
    if (userPausing)
        return 0;
    if (pausing) {
        if (now - reelTime <= REEL_PAUSE_MS)
            return 0;
        reelTime = now;
        pausing = 0;
        pausingDone = 1;
        return 0;
    }
    if (now - reelTime <= REEL_FRAME_MS)
        return 0;
    reelTime = now;
    workerFrame++;
    if (workerFrame >= 15)
        workerFrame = 0;
    reelShift -= 4;
    if (reelShift <= -16)
        reelShift = 0;
    textX -= 4;
    if (textX < textGoneX)
        nextCredit(0);
    if (!pausingDone && textPauseX >= 0 && textX <= textPauseX)
        pausing = 1;
    return drawReel(0);
}

static int drawMenu(int dummy) {
    int i;

    renderSetMode(MODE_MENU);
    clearScreen(PAL_MENU);
    tileStrip(0, 0, MH);
    drawImage(MIMG_LOGO, 8, 10);
    for (i = 0; i < BOX_COUNT; i++)
        drawImage(boxImage[i], boxPos[i][0], boxPos[i][1]);
    if (soundIsEnabled(0))
        drawImage(MIMG_FX, 328 + 27, 120 + 26);
    drawImage(ratingImage[rating], 456 + 32, 120 + 24);
    drawTextCentered(programText, PROGRAM_Y);
    drawReel(0);
    dirty = 1;
    return 1;
}

static int showMenu(int dummy) {
    screen = SCR_MENU;
    if (levelNum > reached[rating])
        levelNum = reached[rating];
    return drawMenu(0);
}

static int setRating(int r) {
    rating = (r + NUM_RATINGS) % NUM_RATINGS;
    levelNum = reached[rating];
    saveProgress(0);
    return drawMenu(0);
}

static int toggleSound(int dummy) {
    soundSetEnabled(!soundIsEnabled(0));
    saveProgress(0);
    return drawMenu(0);
}

static int hitBox(int x, int y) {
    int i;

    for (i = 0; i < BOX_COUNT; i++) {
        if (x < boxPos[i][0] || x >= boxPos[i][0] + BOX_W)
            continue;
        if (y < boxPos[i][1] || y >= boxPos[i][1] + BOX_H)
            continue;
        return i;
    }
    return -1;
}

/* ------------------------------------------------------------------ */
/* level code screen                                                  */

static int drawCode(int dummy) {
    char line[64];

    clearScreen(PAL_MENU);
    tileStrip(0, 0, MH);
    drawText("Enter Code", CODE_X, CODE_Y0, 0, MW);
    lstrcpy(line, codeBuf);
    if (codeState == CODE_TYPING && codeBlink && codePos < 10)
        line[codePos] = '_';
    drawText(line, CODE_X, CODE_Y1, 0, MW);
    switch (codeState) {
    case CODE_VALID:
        wsprintf(line, "Code for %s\nLevel %d", levelRatingName(rating),
                 levelNum + 1);
        drawTextCentered(line, CODE_Y2);
        break;
    case CODE_INVALID:
        drawTextCentered("INCORRECT CODE", CODE_Y2);
        break;
    }
    dirty = 1;
    return 1;
}

static int showCode(int dummy) {
    screen = SCR_CODE;
    renderSetMode(MODE_MENU);
    lstrcpy(codeBuf, "..........");
    codePos = 0;
    codeState = CODE_TYPING;
    codeBlink = 0;
    return drawCode(0);
}

static int checkCode(int dummy) {
    int r;
    int l;

    if (!findCode(codeBuf, &r, &l)) {
        codeState = CODE_INVALID;
        return drawCode(0);
    }
    rating = r;
    levelNum = l;
    markReached(r, l);
    codeState = CODE_VALID;
    return drawCode(0);
}

static int codeChar(int c) {
    if (c >= 'a' && c <= 'z')
        c = c - 'a' + 'A';
    if (codeState != CODE_TYPING) {
        if (c < 'A' || c > 'Z')
            return 0;
        lstrcpy(codeBuf, "..........");
        codePos = 0;
        codeState = CODE_TYPING;
    }
    if (c == 8) {
        if (codePos > 0)
            codeBuf[--codePos] = '.';
        return drawCode(0);
    }
    if (c < 'A' || c > 'Z' || codePos >= 10)
        return 0;
    codeBuf[codePos++] = (char)c;
    if (codePos == 10)
        return checkCode(0);
    return drawCode(0);
}

/* ------------------------------------------------------------------ */
/* preview                                                            */

static BYTE objectPixel(int wx, int wy, BYTE terrain) {
    int i;
    int x;
    int y;
    LevelObject *o;
    ObjectMeta *m;
    BYTE c;

    for (i = level.numObjects - 1; i >= 0; i--) {
        o = &level.objects[i];
        m = &levelObjMeta[o->id];
        if (!m->pixels || m->frameCount == 0)
            continue;
        x = wx - o->left;
        y = wy - o->top;
        if (x < 0 || y < 0 || x >= m->width || y >= m->height)
            continue;
        if (o->flags & ODF_UPSIDEDOWN)
            y = m->height - 1 - y;
        c = m->pixels[(m->previewFrame * m->height + y) * m->width + x];
        if (!c)
            continue;
        if ((o->flags & ODF_ONLYONTERRAIN) && !terrain)
            continue;
        if ((o->flags & ODF_NOOVERWRITE) && terrain)
            continue;
        return c;
    }
    return 0;
}

static int drawLevelThumb(int dummy) {
    BYTE *buf;
    int px;
    int py;
    int wx;
    int wy;
    BYTE t;
    BYTE c;

    buf = menuBuffer(0);
    for (py = 0; py < PREVIEW_H; py++) {
        wy = py * WORLD_H / PREVIEW_H;
        for (px = 0; px < PREVIEW_W; px++) {
            wx = px * WORLD_W / PREVIEW_W;
            t = levelWorld[wy * WORLD_W + wx];
            c = objectPixel(wx, wy, t);
            buf[(PREVIEW_Y + py) * MW + PREVIEW_X + px] = c ? c : t;
        }
    }
    return 1;
}

static int drawPreview(int dummy) {
    int pct;

    renderSetMode(MODE_MENU);
    clearScreen(PAL_LEVEL);
    drawLevelThumb(0);
    tileStrip(78, 78, MH);
    pct = level.lemmingsCount ? level.rescueCount * 100 / level.lemmingsCount : 0;
    wsprintf(text,
             "Level %d %s\n\n\n"
             "          Number of Lemmings %d\n\n"
             "          %d%%%s To Be Saved\n\n"
             "          Release Rate %d\n\n"
             "          Time %d Minutes\n\n"
             "          Rating  %s\n\n\n"
             "     Press mouse button to continue",
             levelNum + 1, level.name, level.lemmingsCount, pct,
             pct < 10 ? "  " : (pct < 100 ? " " : ""), level.releaseRate,
             level.timeLimit, levelRatingName(rating));
    drawText(text, 0, 80, 0, MW);
    dirty = 1;
    return 1;
}

static int applyLevelPalette(int dummy) {
    renderSetColors(level.palette, PAL_LEVEL, 16);
    renderSetColors(level.palette, PAL_TERRAIN, 16);
    return renderApplyPalette(hwndMain);
}

static int showPreview(int dummy) {
    if (!levelLoad(rating, levelNum, &level))
        return showMenu(0);
    applyLevelPalette(0);
    screen = SCR_PREVIEW;
    return drawPreview(0);
}

static int browseLevel(int delta) {
    int n;

    n = levelNum + delta;
    if (n < 0 || n > reached[rating])
        return 0;
    levelNum = n;
    return showPreview(0);
}

/* ------------------------------------------------------------------ */
/* game and postview                                                  */

static int startGame(int dummy) {
    renderSetMode(MODE_GAME);
    gameStart(&level);
    screen = SCR_GAME;
    dirty = 1;
    return 1;
}

static int resultIndex(GameResult *r) {
    if (r->done == 100)
        return 8;
    if (r->done == 0)
        return 0;
    if (r->done < r->target / 2)
        return 1;
    if (r->done < r->target - 5)
        return 2;
    if (r->done < r->target - 1)
        return 3;
    if (r->done == r->target - 1)
        return 4;
    if (r->done == r->target)
        return 5;
    if (r->done < r->target + 20)
        return 6;
    return 7;
}

static int addLines(int count) {
    int n;

    n = lstrlen(text);
    while (count-- > 0 && n < (int)sizeof(text) - 1)
        text[n++] = '\n';
    text[n] = 0;
    return 1;
}

static int buildPostText(GameResult *r) {
    char code[11];
    char tmp[128];
    int codeLevel;

    text[0] = 0;
    if (postCongrats) {
        lstrcpy(text, congratsText);
        addLines(1);
        addLines(18 - countLines(text));
        lstrcat(text, "Press mouse button to continue");
        return 1;
    }
    lstrcpy(text, r->timeUp ? "Your time is up!\n" : "All lemmings accounted for.\n");
    addLines(1);
    wsprintf(tmp, "You rescued %3d%%\nYou needed  %3d%%\n", r->done, r->target);
    lstrcat(text, tmp);
    addLines(1);
    lstrcat(text, resultText[resultIndex(r)]);
    addLines(1);
    addLines(6);
    if (postSuccess) {
        genCode(nextRating, nextLevel, code);
        codeLevel = nextLevel + 1;
    } else {
        genCode(rating, levelNum, code);
        codeLevel = levelNum + 1;
    }
    wsprintf(tmp, "Your Access Code for Level %d\nis %s\n", codeLevel, code);
    lstrcat(text, tmp);
    addLines(3);
    addLines(18 - countLines(text));
    lstrcat(text, postSuccess ? "Press left mouse button for next level\n" :
                                "Press left mouse button to retry level\n");
    lstrcat(text, "Press right mouse button for menu");
    return 1;
}

static int showPostview(int dummy) {
    GameResult *r;

    r = gameGetResult(0);
    postSuccess = r->success;
    nextRating = rating;
    nextLevel = levelNum + 1;
    if (nextLevel >= LEVELS_PER_RATING) {
        nextRating++;
        nextLevel = 0;
    }
    postCongrats = postSuccess && nextRating >= NUM_RATINGS;
    if (postSuccess && !postCongrats)
        markReached(nextRating, nextLevel);
    buildPostText(r);
    screen = SCR_POSTVIEW;
    renderSetMode(MODE_MENU);
    clearScreen(PAL_MENU);
    tileStrip(0, 0, MH);
    drawTextCentered(text, 16);
    dirty = 1;
    return 1;
}

static int leavePostview(int toMenu) {
    if (postSuccess && !postCongrats) {
        rating = nextRating;
        levelNum = nextLevel;
        saveProgress(0);
    }
    if (toMenu || postCongrats)
        return showMenu(0);
    return showPreview(0);
}

/* ------------------------------------------------------------------ */
/* public                                                             */

static int setMenuPalette(int dummy) {
    RGBQUAD q[18];
    int i;

    for (i = 0; i < 16; i++) {
        q[i].rgbRed = menuPal[i][0];
        q[i].rgbGreen = menuPal[i][1];
        q[i].rgbBlue = menuPal[i][2];
        q[i].rgbReserved = 0;
    }
    q[16].rgbRed = 0;
    q[16].rgbGreen = 255;
    q[16].rgbBlue = 0;
    q[16].rgbReserved = 0;
    q[17].rgbRed = 255;
    q[17].rgbGreen = 255;
    q[17].rgbBlue = 255;
    q[17].rgbReserved = 0;
    renderSetColors(q, PAL_MENU, 16);
    renderSetColors(q + 16, COL_GREEN, 2);
    return renderApplyPalette(hwndMain);
}

int menuInit(HWND hwnd) {
    hwndMain = hwnd;
    quit = 0;
    iniInit(0);
    loadProgress(0);
    setMenuPalette(0);
    creditIndex = -1;
    nextCredit(0);
    reelShift = 0;
    workerFrame = 0;
    userPausing = 0;
    reelTime = blinkTime = timeGetTime();
    return showMenu(0);
}

int menuShutdown(int dummy) {
    return saveProgress(0);
}

int menuUpdate(DWORD now) {
    int changed;

    switch (screen) {
    case SCR_MENU:
        if (reelTick(now))
            dirty = 1;
        break;
    case SCR_CODE:
        if (now - blinkTime >= BLINK_MS) {
            blinkTime = now;
            codeBlink = !codeBlink;
            if (codeState == CODE_TYPING)
                drawCode(0);
        }
        break;
    case SCR_GAME:
        changed = gameUpdate(now);
        if (gameIsFinished(0))
            return showPostview(0);
        if (changed || dirty) {
            gameDraw(renderGetBuffer(0));
            dirty = 1;
        }
        break;
    }
    changed = dirty;
    dirty = 0;
    return changed;
}

int menuMouseMove(int x, int y, int buttons) {
    if (screen != SCR_GAME)
        return 0;
    gameMouseMove(x, y, buttons);
    dirty = 1;
    return 1;
}

int menuMouseDown(int x, int y, int button, int dbl) {
    if (screen == SCR_GAME) {
        gameMouseDown(x, y, button, dbl);
        dirty = 1;
        return 1;
    }
    y -= MENU_Y;
    switch (screen) {
    case SCR_PREVIEW:
        if (button == MBTN_LEFT)
            return startGame(0);
        return showMenu(0);
    case SCR_POSTVIEW:
        return leavePostview(button != MBTN_LEFT);
    case SCR_CODE:
        return showMenu(0);
    }
    switch (hitBox(x, y)) {
    case BOX_PLAY:
        return showPreview(0);
    case BOX_CODE:
        return showCode(0);
    case BOX_MUSIC:
        return toggleSound(0);
    case BOX_RATING:
        return setRating(rating + (button == MBTN_LEFT ? 1 : -1));
    case BOX_EXIT:
        quit = 1;
        return 1;
    }
    return 0;
}

int menuMouseUp(int x, int y, int button) {
    if (screen == SCR_GAME)
        return gameMouseUp(x, y, button);
    return 0;
}

static int menuKey(int key) {
    switch (key) {
    case VK_RETURN:
    case VK_F1:
        return showPreview(0);
    case VK_F2:
        return showCode(0);
    case VK_F3:
        return toggleSound(0);
    case VK_UP:
        return setRating(rating + 1);
    case VK_DOWN:
        return setRating(rating - 1);
    case VK_SPACE:
        userPausing = !userPausing;
        return 1;
    case VK_ESCAPE:
        quit = 1;
        return 1;
    }
    return 0;
}

int menuKeyDown(int key) {
    switch (screen) {
    case SCR_GAME:
        dirty = 1;
        return gameKeyDown(key);
    case SCR_MENU:
        return menuKey(key);
    case SCR_PREVIEW:
        switch (key) {
        case VK_RETURN:
        case VK_SPACE:
            return startGame(0);
        case VK_ESCAPE:
            return showMenu(0);
        case VK_LEFT:
            return browseLevel(-1);
        case VK_RIGHT:
            return browseLevel(1);
        }
        return 0;
    case SCR_POSTVIEW:
        switch (key) {
        case VK_RETURN:
        case VK_SPACE:
            return leavePostview(0);
        case VK_ESCAPE:
            return leavePostview(1);
        }
        return 0;
    case SCR_CODE:
        switch (key) {
        case VK_ESCAPE:
            return showMenu(0);
        case VK_RETURN:
            if (codeState == CODE_TYPING)
                return checkCode(0);
            return showMenu(0);
        }
        return 0;
    }
    return 0;
}

int menuKeyUp(int key) {
    if (screen == SCR_GAME)
        return gameKeyUp(key);
    return 0;
}

int menuChar(int c) {
    if (screen != SCR_CODE)
        return 0;
    return codeChar(c);
}

int menuWantsQuit(int dummy) {
    return quit;
}

int menuCursor(int dummy) {
    if (screen != SCR_GAME)
        return CUR_ARROW;
    return gameCursorOnLemming(0) ? CUR_BOX : CUR_CROSS;
}
