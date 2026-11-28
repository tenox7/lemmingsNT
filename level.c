#include "level.h"
#include "dat.h"
#include "resource.h"
#include <string.h>

#define LVL_SIZE 2048
#define GROUND_SIZE 1056
#define ODD_REC_SIZE 56
#define ODD_RECS 80
#define OBJ_POOL_SIZE 196608
#define SPEC_W 960
#define SPEC_H 160
#define SPEC_CHUNK_H 40
#define SPEC_X 304

BYTE levelWorld[WORLD_W * WORLD_H];
ObjectMeta levelObjMeta[MAX_OBJ_META];

static BYTE objPool[OBJ_POOL_SIZE];
static BYTE terrainData[DAT_MAX_DECOMP];
static BYTE objectData[DAT_MAX_DECOMP];
static BYTE workBuf[DAT_MAX_DECOMP];
static BYTE imgBuf[65536];
static BYTE specChunk[SPEC_W * SPEC_CHUNK_H * 3 / 8];

typedef struct {
    int width;
    int height;
    int imageLoc;
    int maskLoc;
} TerrainMeta;

static TerrainMeta terrainMeta[64];

/* DOS level order: value - 1, bit 0 = odd table clone, rest / 2 = level index */
static const BYTE levelOrder[NUM_RATINGS][LEVELS_PER_RATING] = {
    { 147, 155, 157, 149, 151, 153, 159,  14,  22,  54,
       70,  16,  29,  32,  38,  42,  48,  72,  84, 104,
      138,  23,  68,  96,  98, 116,  78, 100, 108, 134 },
    {   1,  30,  36,  50,  52,  56,  58,  80, 102, 120,
      128, 130, 136,   5, 148, 152, 154, 156, 160,   7,
       11,  13,  15,  17,  19,  21,  25,  27,  33,  31 },
    {  37,  39,  41,  43,  45,  47,  49,  51,  53,  55,
       57,  59,  61,  63,   3,  65,  67,  69,  71,  73,
       75,  77,  79,  81,  83,  85,  87,  89,  35, 111 },
    {  91,  93,  95,  97,  99, 101, 103, 105, 107, 109,
      112, 113, 115, 117, 119, 121, 123, 125, 127, 150,
      129,   9, 131, 133, 135, 137, 139, 141, 143, 145 }
};

static const char *ratingNames[NUM_RATINGS] = {
    "Fun", "Tricky", "Taxing", "Mayhem"
};

/* fixed in-level colors 0..7, DOS 6 bit values */
static const BYTE inLevelPal[8][3] = {
    {  0,  0,  0 }, { 16, 16, 56 }, {  0, 44,  0 }, { 60, 52, 52 },
    { 44, 44,  0 }, { 60,  8,  8 }, { 32, 32, 32 }, {  0,  0,  0 }
};

const char *levelRatingName(int rating) {
    if (rating < 0 || rating >= NUM_RATINGS)
        return "";
    return ratingNames[rating];
}

static int rdBE16(BYTE *p) {
    return (p[0] << 8) | p[1];
}

static int rdLE16(BYTE *p) {
    return p[0] | (p[1] << 8);
}

static int setColor(RGBQUAD *q, int r, int g, int b) {
    q->rgbRed = (BYTE)(r << 2);
    q->rgbGreen = (BYTE)(g << 2);
    q->rgbBlue = (BYTE)(b << 2);
    q->rgbReserved = 0;
    return 1;
}

static int readLevelRecord(int rating, int num, BYTE *lvl) {
    DWORD oddSize;
    BYTE *odd;
    int b;
    int isOdd;

    b = levelOrder[rating][num] - 1;
    isOdd = b & 1;
    b >>= 1;
    if (datLoadPart(IDR_LEVEL000 + b / 8, b % 8, lvl, LVL_SIZE) != LVL_SIZE)
        return 0;
    if (!isOdd)
        return 1;
    odd = resLoad(IDR_ODDTABLE, &oddSize);
    if (!odd || (int)oddSize < (b + 1) * ODD_REC_SIZE)
        return 0;
    odd += b * ODD_REC_SIZE;
    memcpy(lvl, odd, 24);
    memcpy(lvl + 0x7E0, odd + 24, 32);
    return 1;
}

static int parseInfo(BYTE *lvl, Level *lv) {
    int i;
    int n;

    lv->releaseRate = rdBE16(lvl + 0x00) % 256;
    lv->lemmingsCount = rdBE16(lvl + 0x02);
    lv->rescueCount = rdBE16(lvl + 0x04);
    lv->timeLimit = rdBE16(lvl + 0x06) % 256;
    for (i = 0; i < NUM_SKILLS; i++)
        lv->skills[i] = rdBE16(lvl + 0x08 + i * 2) % 256;
    lv->screenPos = rdBE16(lvl + 0x18);
    lv->graphicSet = rdBE16(lvl + 0x1A) % 256;
    lv->graphicSetEx = rdBE16(lvl + 0x1C) % 256;
    memcpy(lv->name, lvl + 0x7E0, 32);
    lv->name[32] = 0;
    for (n = 31; n >= 0 && lv->name[n] == ' '; n--)
        lv->name[n] = 0;
    for (n = 0; lv->name[n] == ' '; n++)
        ;
    if (n > 0)
        memmove(lv->name, lv->name + n, strlen(lv->name + n) + 1);
    if (lv->graphicSet > 4)
        lv->graphicSet = 0;
    return 1;
}

static int parseObjects(BYTE *lvl, Level *lv) {
    int i;
    BYTE *p;
    LevelObject *o;

    lv->numObjects = 0;
    for (i = 0; i < MAX_LEVEL_OBJECTS; i++) {
        p = lvl + 0x20 + i * 8;
        if (!(p[0] | p[1] | p[2] | p[3] | p[4] | p[5] | p[6] | p[7]))
            continue;
        o = &lv->objects[lv->numObjects++];
        o->left = (((p[0] << 8) | p[1]) & ~7) - 16;
        o->top = (p[2] << 8) | p[3];
        if (o->top > 32767)
            o->top -= 65536;
        o->id = p[5] & 15;
        o->flags = 0;
        if (p[6] & 0x80)
            o->flags |= ODF_NOOVERWRITE;
        if (p[6] & 0x40)
            o->flags |= ODF_ONLYONTERRAIN;
        if (p[7] == 0x8F)
            o->flags |= ODF_UPSIDEDOWN;
        o->fake = i >= 16;
    }
    return 1;
}

static int parseSteel(BYTE *lvl, Level *lv) {
    int i;
    BYTE *p;
    LevelSteel *s;

    lv->numSteel = 0;
    for (i = 0; i < MAX_LEVEL_STEEL; i++) {
        p = lvl + 0x760 + i * 4;
        if (!(p[0] | p[1] | p[2] | p[3]))
            continue;
        s = &lv->steel[lv->numSteel++];
        s->left = ((p[0] << 1) + ((p[1] & 0x80) >> 7)) * 4 - 16;
        s->top = (p[1] & 0x7F) * 4;
        s->width = (p[2] >> 4) * 4 + 4;
        s->height = (p[2] & 15) * 4 + 4;
    }
    return 1;
}

static int buildPalette(BYTE *ground, Level *lv) {
    int i;
    BYTE *p;

    for (i = 0; i < 8; i++)
        setColor(&lv->palette[i], inLevelPal[i][0], inLevelPal[i][1],
                 inLevelPal[i][2]);
    p = ground + 0x3D8;
    for (i = 0; i < 8; i++)
        setColor(&lv->palette[8 + i], p[i * 3] & 63, p[i * 3 + 1] & 63,
                 p[i * 3 + 2] & 63);
    lv->palette[7] = lv->palette[8];
    return 1;
}

static int parseGround(BYTE *ground) {
    int i;
    BYTE *p;
    ObjectMeta *m;
    TerrainMeta *t;
    int base;
    int size;

    memset(levelObjMeta, 0, sizeof(levelObjMeta));
    for (i = 0; i < MAX_OBJ_META; i++) {
        p = ground + i * 28;
        m = &levelObjMeta[i];
        m->animType = rdLE16(p) & 3;
        m->startFrame = p[2];
        m->frameCount = p[3];
        m->width = p[4];
        m->height = p[5];
        m->triggerLeft = rdLE16(p + 14) * 4;
        m->triggerTop = rdLE16(p + 16) * 4 - 4;
        m->triggerWidth = p[18] * 4;
        m->triggerHeight = p[19] * 4;
        m->triggerEffect = p[20];
        m->sound = p[27];
        base = rdLE16(p + 21);
        size = rdLE16(p + 6);
        m->previewFrame = size ? (rdLE16(p + 23) - base) / size : 0;
        if (m->previewFrame < 0 || m->previewFrame >= m->frameCount)
            m->previewFrame = 0;
        if (m->startFrame >= m->frameCount)
            m->startFrame = 0;
    }
    for (i = 0; i < 64; i++) {
        p = ground + 0x1C0 + i * 8;
        t = &terrainMeta[i];
        t->width = p[0];
        t->height = p[1];
        t->imageLoc = rdLE16(p + 2);
        t->maskLoc = rdLE16(p + 4);
    }
    return 1;
}

/* object frames are 4 bit planar, colour 0 is transparent */
static int decodePlanes(BYTE *src, int srcLen, int pos, int count, int bpp,
                        BYTE *dest) {
    int plane;
    int px;
    int bits;
    int bitLen;

    memset(dest, 0, count);
    for (plane = 0; plane < bpp; plane++) {
        bitLen = 0;
        bits = 0;
        for (px = 0; px < count; px++) {
            if (bitLen == 0) {
                if (pos >= srcLen)
                    return 0;
                bits = src[pos++];
                bitLen = 8;
            }
            if (bits & 0x80)
                dest[px] |= (BYTE)(1 << plane);
            bits = (bits << 1) & 0xFF;
            bitLen--;
        }
    }
    return 1;
}

static int loadObjectSprites(BYTE *ground, int objLen) {
    int i;
    int f;
    int used;
    int frameSize;
    int loc;
    int step;
    ObjectMeta *m;
    BYTE *p;

    used = 0;
    for (i = 0; i < MAX_OBJ_META; i++) {
        m = &levelObjMeta[i];
        p = ground + i * 28;
        frameSize = m->width * m->height;
        if (frameSize == 0 || m->frameCount == 0) {
            m->frameCount = 0;
            continue;
        }
        if (used + frameSize * m->frameCount > OBJ_POOL_SIZE) {
            m->frameCount = 0;
            continue;
        }
        m->pixels = objPool + used;
        used += frameSize * m->frameCount;
        loc = rdLE16(p + 21);
        step = rdLE16(p + 6);
        for (f = 0; f < m->frameCount; f++) {
            decodePlanes(objectData, objLen, loc, frameSize, 4,
                         m->pixels + f * frameSize);
            loc += step;
        }
    }
    return 1;
}

/* terrain: 3 colour planes then the mask plane, colours map to 8..15 */
static int decodeTerrain(TerrainMeta *t, int len) {
    int count;
    int px;
    int bits;
    int bitLen;
    int pos;

    count = t->width * t->height;
    if (count == 0 || count > (int)sizeof(imgBuf))
        return 0;
    if (!decodePlanes(terrainData, len, t->imageLoc, count, 3, imgBuf))
        return 0;
    pos = t->maskLoc;
    bitLen = 0;
    bits = 0;
    for (px = 0; px < count; px++) {
        if (bitLen == 0) {
            if (pos >= len)
                return 0;
            bits = terrainData[pos++];
            bitLen = 8;
        }
        if (bits & 0x80)
            imgBuf[px] = (BYTE)(imgBuf[px] | 8);
        else
            imgBuf[px] = 0;
        bits = (bits << 1) & 0xFF;
        bitLen--;
    }
    return 1;
}

static int drawTerrainPiece(TerrainMeta *t, int x, int y, int flags) {
    int tx;
    int ty;
    int sy;
    int wx;
    int wy;
    BYTE c;
    BYTE *dst;

    for (ty = 0; ty < t->height; ty++) {
        wy = y + ty;
        if (wy < 0 || wy >= WORLD_H)
            continue;
        sy = (flags & 2) ? t->height - 1 - ty : ty;
        for (tx = 0; tx < t->width; tx++) {
            wx = x + tx;
            if (wx < 0 || wx >= WORLD_W)
                continue;
            c = imgBuf[sy * t->width + tx];
            if (!c)
                continue;
            dst = &levelWorld[wy * WORLD_W + wx];
            if (flags & 4) {
                if (!*dst)
                    *dst = (BYTE)(128 + c);
                continue;
            }
            if (flags & 1) {
                *dst = 0;
                continue;
            }
            *dst = (BYTE)(128 + c);
        }
    }
    return 1;
}

static int drawTerrain(BYTE *lvl, int len) {
    int i;
    BYTE *p;
    int x;
    int y;
    int id;
    int flags;

    for (i = 0; i < 400; i++) {
        p = lvl + 0x120 + i * 4;
        if (p[0] == 0xFF && p[1] == 0xFF && p[2] == 0xFF && p[3] == 0xFF)
            continue;
        x = ((p[0] & 15) << 8) + p[1] - 16;
        flags = p[0] >> 5;
        y = (p[2] << 1) + ((p[3] & 0x80) >> 7);
        if (y >= 256)
            y -= 512;
        y -= 4;
        id = p[3] & 63;
        if (!decodeTerrain(&terrainMeta[id], len))
            continue;
        drawTerrainPiece(&terrainMeta[id], x, y, flags);
    }
    return 1;
}

static int drawSpecChunk(int row) {
    int count;
    int px;
    int x;
    int y;
    BYTE c;

    count = SPEC_W * SPEC_CHUNK_H;
    if (!decodePlanes(specChunk, sizeof(specChunk), 0, count, 3, imgBuf))
        return 0;
    for (px = 0; px < count; px++) {
        c = imgBuf[px];
        if (!c)
            continue;
        x = SPEC_X + px % SPEC_W;
        y = row + px / SPEC_W;
        if (x < WORLD_W && y < WORLD_H)
            levelWorld[y * WORLD_W + x] = (BYTE)(128 + 8 + c);
    }
    return 1;
}

/* VGASPEC: palette header (40 bytes), then 4 RLE chunks of 960x40x3 */
static int loadSpecial(int spec, Level *lv) {
    int len;
    int pos;
    int out;
    int row;
    int cnt;
    int i;
    BYTE b;

    len = datLoadPart(IDR_VGASPEC0 + spec, 0, workBuf, sizeof(workBuf));
    if (len < 40)
        return 0;
    for (i = 0; i < 8; i++)
        setColor(&lv->palette[8 + i], workBuf[i * 3] & 63,
                 workBuf[i * 3 + 1] & 63, workBuf[i * 3 + 2] & 63);
    setColor(&lv->palette[8], 31, 31, 0);
    lv->palette[7] = lv->palette[8];

    pos = 40;
    out = 0;
    row = 0;
    while (pos < len && row < SPEC_H) {
        b = workBuf[pos++];
        if (b == 128) {
            drawSpecChunk(row);
            row += SPEC_CHUNK_H;
            out = 0;
            continue;
        }
        if (b < 128) {
            cnt = b + 1;
            while (cnt-- > 0 && pos < len) {
                if (out < (int)sizeof(specChunk))
                    specChunk[out++] = workBuf[pos];
                pos++;
            }
            continue;
        }
        cnt = 257 - b;
        if (pos >= len)
            break;
        b = workBuf[pos++];
        while (cnt-- > 0)
            if (out < (int)sizeof(specChunk))
                specChunk[out++] = b;
    }
    return 1;
}

int levelLoad(int rating, int num, Level *lv) {
    BYTE lvl[LVL_SIZE];
    BYTE *ground;
    DWORD groundSize;
    DatFile vga;
    int terrLen;
    int objLen;

    memset(lv, 0, sizeof(Level));
    memset(levelWorld, 0, sizeof(levelWorld));
    if (rating < 0 || rating >= NUM_RATINGS)
        return 0;
    if (num < 0 || num >= LEVELS_PER_RATING)
        return 0;
    if (!readLevelRecord(rating, num, lvl))
        return 0;
    parseInfo(lvl, lv);
    parseObjects(lvl, lv);
    parseSteel(lvl, lv);

    ground = resLoad(IDR_GROUND0O + lv->graphicSet, &groundSize);
    if (!ground || groundSize < GROUND_SIZE)
        return 0;
    parseGround(ground);
    buildPalette(ground, lv);

    if (!datOpen(&vga, IDR_VGAGR0 + lv->graphicSet))
        return 0;
    terrLen = datDecompress(&vga, 0, terrainData, sizeof(terrainData));
    objLen = datDecompress(&vga, 1, objectData, sizeof(objectData));
    if (objLen <= 0)
        return 0;
    loadObjectSprites(ground, objLen);

    if (lv->graphicSetEx > 0)
        return loadSpecial((lv->graphicSetEx - 1) & 3, lv);
    if (terrLen <= 0)
        return 0;
    return drawTerrain(lvl, terrLen);
}
