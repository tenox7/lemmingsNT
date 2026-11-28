#include "sprite.h"
#include "dat.h"
#include "resource.h"
#include <string.h>

#define ANIM_POOL_SIZE 81920
#define MENU_POOL_SIZE 204800
#define PURPLE_COUNT (PURPLE_LAST - PURPLE_FIRST + 1)

typedef struct {
    int offset;
    int frames;
    int width;
    int height;
    int bpp;
    int footX;
    int footY;
    int loop;
} AnimDef;

static const AnimDef animDefs[ANIM_COUNT] = {
    { 0x0000,  8, 16, 10, 2,  8, 10, 1 },
    { 0x0140,  1, 16, 10, 2,  8, 10, 0 },
    { 0x0168,  8, 16, 10, 2,  8, 10, 1 },
    { 0x02A8,  1, 16, 10, 2,  8, 10, 0 },
    { 0x02D0, 16, 16, 14, 3,  8, 12, 1 },
    { 0x0810,  8, 16, 12, 2,  8, 12, 1 },
    { 0x0990,  8, 16, 12, 2,  8, 12, 1 },
    { 0x0B10, 16, 16, 10, 2,  8, 10, 0 },
    { 0x0D90,  8, 16, 12, 2,  8, 12, 0 },
    { 0x0F10,  8, 16, 12, 2,  8, 12, 0 },
    { 0x1090, 16, 16, 13, 3,  8, 13, 1 },
    { 0x1570, 16, 16, 13, 3,  8, 13, 1 },
    { 0x1A50, 32, 16, 10, 3,  8, 10, 1 },
    { 0x21D0, 32, 16, 10, 3,  8, 10, 1 },
    { 0x2950, 24, 16, 13, 3,  8, 13, 1 },
    { 0x30A0, 24, 16, 13, 3,  8, 13, 1 },
    { 0x37F0,  4, 16, 10, 2,  8, 10, 1 },
    { 0x3890,  4, 16, 10, 2,  8, 10, 1 },
    { 0x3930,  8, 16, 16, 3,  8, 16, 1 },
    { 0x3C30,  8, 16, 16, 3,  8, 16, 1 },
    { 0x3F30, 16, 16, 10, 2,  8, 10, 0 },
    { 0x41B0,  8, 16, 13, 2,  8, 13, 0 },
    { 0x4350, 14, 16, 14, 4,  8, 14, 0 },
    { 0x4970, 16, 16, 10, 2,  8, 10, 1 },
    { 0x4BF0,  8, 16, 10, 2,  8, 10, 0 },
    { 0x4D30,  8, 16, 10, 2,  8, 10, 0 },
    { 0x4E70, 16, 16, 10, 2,  8, 10, 0 },
    { 0x50F0,  1, 32, 32, 3, 16, 25, 0 }
};

typedef struct {
    int section;
    int offset;
    int width;
    int height;
    int bpp;
} ImageDef;

static const ImageDef imageDefs[MIMG_COUNT] = {
    { 3, 0x0000, 320, 104, 2 },
    { 3, 0x2080, 632,  94, 4 },
    { 3, 0x9488, 120,  61, 4 },
    { 3, 0xA2D4, 120,  61, 4 },
    { 3, 0xB120, 120,  61, 4 },
    { 3, 0xBF6C, 120,  61, 4 },
    { 3, 0xCDB8, 120,  61, 4 },
    { 3, 0xDC04, 120,  61, 4 },
    { 3, 0xEA50,  64,  31, 4 },
    { 3, 0xEE30,  64,  31, 4 },
    { 4, 0x5A80,  72,  27, 4 },
    { 4, 0x5E4C,  72,  27, 4 },
    { 4, 0x6218,  72,  27, 4 },
    { 4, 0x65E4,  72,  27, 4 },
    { 4, 0x5A00,  16,  16, 4 }
};

static BYTE animPool[ANIM_POOL_SIZE];
static BYTE menuPool[MENU_POOL_SIZE];
static BYTE secBuf[DAT_MAX_DECOMP];
static int menuPoolUsed;

static Animation anims[ANIM_COUNT];
static Image images[MIMG_COUNT];
static BYTE maskBash[2][4][16 * 10];
static BYTE maskMine[2][2][16 * 13];
static BYTE maskExplode[16 * 22];
static BYTE maskDigits[5][8 * 8];
static BYTE panelPixels[PANEL_W * PANEL_H];
static BYTE infoFont[38][8 * 16];
static BYTE skillFont[10][2][8 * 8];
static BYTE *purpleFont[PURPLE_COUNT];
static BYTE *scroller[2][SCROLLER_FRAMES];

/* decode one planar image: all bits of plane 0, then plane 1, ... */
static int decodePlanar(BYTE *src, int srcLen, int pos, int w, int h,
                        int bpp, BYTE *dest) {
    int count;
    int plane;
    int px;
    int bits;
    int bitLen;

    count = w * h;
    memset(dest, 0, count);
    for (plane = 0; plane < bpp; plane++) {
        bitLen = 0;
        bits = 0;
        for (px = 0; px < count; px++) {
            if (bitLen == 0) {
                if (pos >= srcLen)
                    return -1;
                bits = src[pos++];
                bitLen = 8;
            }
            if (bits & 0x80)
                dest[px] |= (BYTE)(1 << plane);
            bits = (bits << 1) & 0xFF;
            bitLen--;
        }
    }
    return pos;
}

static BYTE *menuAlloc(int size) {
    BYTE *p;

    if (menuPoolUsed + size > MENU_POOL_SIZE)
        return NULL;
    p = menuPool + menuPoolUsed;
    menuPoolUsed += size;
    return p;
}

static int loadAnims(int size) {
    int i;
    int f;
    int pos;
    int used;
    int frameSize;
    const AnimDef *d;
    Animation *a;

    used = 0;
    for (i = 0; i < ANIM_COUNT; i++) {
        d = &animDefs[i];
        a = &anims[i];
        frameSize = d->width * d->height;
        if (used + frameSize * d->frames > ANIM_POOL_SIZE)
            return 0;
        a->pixels = animPool + used;
        a->numFrames = d->frames;
        a->width = d->width;
        a->height = d->height;
        a->footX = d->footX;
        a->footY = d->footY;
        a->loop = d->loop;
        pos = d->offset;
        for (f = 0; f < d->frames && pos >= 0; f++)
            pos = decodePlanar(secBuf, size, pos, d->width, d->height, d->bpp,
                               a->pixels + f * frameSize);
        used += frameSize * d->frames;
    }
    return 1;
}

static int loadMasks(int size) {
    int pos;
    int i;
    int f;

    pos = 0;
    for (i = 0; i < 2; i++)
        for (f = 0; f < 4 && pos >= 0; f++)
            pos = decodePlanar(secBuf, size, pos, 16, 10, 1, maskBash[i][f]);
    for (i = 0; i < 2; i++)
        for (f = 0; f < 2 && pos >= 0; f++)
            pos = decodePlanar(secBuf, size, pos, 16, 13, 1, maskMine[i][f]);
    if (pos >= 0)
        pos = decodePlanar(secBuf, size, pos, 16, 22, 1, maskExplode);
    for (f = 0; f < 5 && pos >= 0; f++)
        pos = decodePlanar(secBuf, size, pos, 8, 8, 1, maskDigits[f]);
    return pos >= 0;
}

static int loadPanel(int size) {
    int pos;
    int i;

    pos = decodePlanar(secBuf, size, 0, PANEL_W, PANEL_H, 4, panelPixels);
    pos = 0x1900;
    for (i = 0; i < 38 && pos >= 0; i++)
        pos = decodePlanar(secBuf, size, pos, 8, 16, 3, infoFont[i]);
    return pos >= 0;
}

static int loadSkillFont(int size) {
    int pos;
    int d;

    pos = 0x1900;
    for (d = 0; d < 10 && pos >= 0; d++) {
        pos = decodePlanar(secBuf, size, pos, 8, 8, 1, skillFont[d][0]);
        if (pos >= 0)
            pos = decodePlanar(secBuf, size, pos, 8, 8, 1, skillFont[d][1]);
    }
    return pos >= 0;
}

static int loadImages(int section, int size) {
    int i;
    const ImageDef *d;

    for (i = 0; i < MIMG_COUNT; i++) {
        d = &imageDefs[i];
        if (d->section != section)
            continue;
        images[i].width = d->width;
        images[i].height = d->height;
        images[i].pixels = menuAlloc(d->width * d->height);
        if (!images[i].pixels)
            return 0;
        decodePlanar(secBuf, size, d->offset, d->width, d->height, d->bpp,
                     images[i].pixels);
    }
    return 1;
}

static int loadFontAndScrollers(int size) {
    int i;
    int s;
    int pos;

    pos = 0x69B0;
    for (i = 0; i < PURPLE_COUNT; i++) {
        purpleFont[i] = menuAlloc(16 * 16);
        if (!purpleFont[i] || pos < 0)
            return 0;
        pos = decodePlanar(secBuf, size, pos, 16, 16, 3, purpleFont[i]);
    }
    for (s = 0; s < 2; s++) {
        pos = s ? 0x4200 : 0x2A00;
        for (i = 0; i < SCROLLER_FRAMES; i++) {
            scroller[s][i] = menuAlloc(48 * 16);
            if (!scroller[s][i] || pos < 0)
                return 0;
            pos = decodePlanar(secBuf, size, pos, 48, 16, 4, scroller[s][i]);
        }
    }
    return 1;
}

int spriteInit(int dummy) {
    DatFile mainDat;
    int size;

    menuPoolUsed = 0;
    if (!datOpen(&mainDat, IDR_MAIN))
        return 0;

    size = datDecompress(&mainDat, 0, secBuf, sizeof(secBuf));
    if (size <= 0 || !loadAnims(size))
        return 0;
    size = datDecompress(&mainDat, 1, secBuf, sizeof(secBuf));
    if (size <= 0 || !loadMasks(size))
        return 0;
    size = datDecompress(&mainDat, 2, secBuf, sizeof(secBuf));
    if (size <= 0 || !loadSkillFont(size))
        return 0;
    size = datDecompress(&mainDat, 3, secBuf, sizeof(secBuf));
    if (size <= 0 || !loadImages(3, size))
        return 0;
    size = datDecompress(&mainDat, 4, secBuf, sizeof(secBuf));
    if (size <= 0 || !loadImages(4, size) || !loadFontAndScrollers(size))
        return 0;
    size = datDecompress(&mainDat, 6, secBuf, sizeof(secBuf));
    if (size <= 0 || !loadPanel(size))
        return 0;
    return 1;
}

Animation *spriteGetAnim(int animId) {
    if (animId < 0 || animId >= ANIM_COUNT)
        return &anims[0];
    return &anims[animId];
}

BYTE *spriteGetMask(int type, int frame) {
    switch (type) {
    case MASK_BASH:     return maskBash[0][frame & 3];
    case MASK_BASH_RTL: return maskBash[1][frame & 3];
    case MASK_MINE:     return maskMine[0][frame & 1];
    case MASK_MINE_RTL: return maskMine[1][frame & 1];
    case MASK_EXPLODE:  return maskExplode;
    case MASK_DIGITS:   return maskDigits[frame < 0 ? 0 : frame % 5];
    }
    return maskExplode;
}

BYTE *spriteGetPanel(int dummy) {
    return panelPixels;
}

/* info font order: '%', '0'..'9', '-', 'A'..'Z'; NULL = blank */
BYTE *spriteGetInfoChar(int c) {
    if (c >= 'a' && c <= 'z')
        c = c - 'a' + 'A';
    if (c == '%')
        return infoFont[0];
    if (c >= '0' && c <= '9')
        return infoFont[c - '0' + 1];
    if (c == '-')
        return infoFont[11];
    if (c >= 'A' && c <= 'Z')
        return infoFont[c - 'A' + 12];
    return NULL;
}

/* skill digit glyphs: index 1 = left half, 0 = right half */
BYTE *spriteGetSkillDigit(int digit, int left) {
    if (digit < 0 || digit > 9)
        digit = 0;
    return skillFont[digit][left ? 1 : 0];
}

Image *spriteGetImage(int id) {
    if (id < 0 || id >= MIMG_COUNT)
        id = 0;
    return &images[id];
}

BYTE *spriteGetPurpleChar(int c) {
    if (c < PURPLE_FIRST || c > PURPLE_LAST)
        return NULL;
    return purpleFont[c - PURPLE_FIRST];
}

BYTE *spriteGetScroller(int right, int frame) {
    return scroller[right ? 1 : 0][frame % SCROLLER_FRAMES];
}
