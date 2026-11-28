#include "game.h"
#include "level.h"
#include "sprite.h"
#include "render.h"
#include "sound.h"
#include "dat.h"
#include "resource.h"
#include <string.h>

/* not in the NT 3.1 headers */
#ifndef VK_OEM_PLUS
#define VK_OEM_PLUS 0xBB
#endif
#ifndef VK_OEM_MINUS
#define VK_OEM_MINUS 0xBD
#endif

/* game mechanics follow the DOS Lemmings rules as documented by Lemmix */

#define MAX_LEMMINGS 128

#define LEMMING_MIN_X 0
#define LEMMING_MAX_X 1647
#define LEMMING_MAX_Y 163
#define HEAD_MIN_Y (-5)
#define MAX_FALLDISTANCE 60
#define PARTICLE_FRAMECOUNT 52
#define PARTICLE_FRAMES 51
#define PARTICLE_COUNT 80

#define OM_W ((1647 + 16) / 4)
#define OM_H ((175 + 16) / 4)
#define OM_ADD 4

#define DOM_NONE        128
#define DOM_EXIT        129
#define DOM_FORCELEFT   130
#define DOM_FORCERIGHT  131
#define DOM_WATER       133
#define DOM_FIRE        134
#define DOM_ONEWAYLEFT  135
#define DOM_ONEWAYRIGHT 136
#define DOM_STEEL       137
#define DOM_BLOCKER     138

#define BA_NONE       0
#define BA_WALKING    1
#define BA_JUMPING    2
#define BA_DIGGING    3
#define BA_CLIMBING   4
#define BA_DROWNING   5
#define BA_HOISTING   6
#define BA_BUILDING   7
#define BA_BASHING    8
#define BA_MINING     9
#define BA_FALLING    10
#define BA_FLOATING   11
#define BA_SPLATTING  12
#define BA_EXITING    13
#define BA_VAPORIZING 14
#define BA_BLOCKING   15
#define BA_SHRUGGING  16
#define BA_OHNOING    17
#define BA_EXPLODING  18
#define BA_COUNT      19

/* skill panel buttons */
#define BTN_SLOWER  0
#define BTN_FASTER  1
#define BTN_CLIMBER 2
#define BTN_FLOATER 3
#define BTN_BOMBER  4
#define BTN_BLOCKER 5
#define BTN_BUILDER 6
#define BTN_BASHER  7
#define BTN_MINER   8
#define BTN_DIGGER  9
#define BTN_PAUSE   10
#define BTN_NUKE    11
#define BTN_COUNT   12

#define MINIMAP_X 208
#define MINIMAP_Y 18
#define MINIMAP_W 104
#define MINIMAP_H 20
#define MAX_SCROLL (WORLD_W - GAME_W)

typedef struct {
    int x;
    int y;
    int dx;
    int action;
    int anim;
    int frame;
    int maxFrame;
    int loop;
    int endOfAnim;
    int frameLeftDx;
    int frameTopDy;
    int fallen;
    int explosionTimer;
    int isClimber;
    int isFloater;
    int isBlocking;
    int isNewDigger;
    int bricksLeft;
    int floatIndex;
    int objectBelow;
    int objectInFront;
    int removed;
    int particleTimer;
    int particleFrame;
    BYTE savedMap[9];
} Lemming;

typedef struct {
    LevelObject *obj;
    ObjectMeta *meta;
    int frame;
    int triggered;
} ObjInfo;

typedef struct {
    int dy;
    int frame;
} FloatParam;

static const FloatParam floatTable[16] = {
    { 3, 1 }, { 3, 2 }, { 3, 3 }, { 3, 5 }, { -1, 5 }, { 0, 5 }, { 1, 5 },
    { 1, 5 }, { 2, 5 }, { 2, 6 }, { 2, 7 }, { 2, 7 }, { 2, 6 }, { 2, 5 },
    { 2, 4 }, { 2, 4 }
};

static const int animIndex[BA_COUNT][2] = {
    { ANIM_WALK,    ANIM_WALK_RTL },
    { ANIM_WALK,    ANIM_WALK_RTL },
    { ANIM_JUMP,    ANIM_JUMP_RTL },
    { ANIM_DIG,     ANIM_DIG },
    { ANIM_CLIMB,   ANIM_CLIMB_RTL },
    { ANIM_DROWN,   ANIM_DROWN },
    { ANIM_HOIST,   ANIM_HOIST_RTL },
    { ANIM_BUILD,   ANIM_BUILD_RTL },
    { ANIM_BASH,    ANIM_BASH_RTL },
    { ANIM_MINE,    ANIM_MINE_RTL },
    { ANIM_FALL,    ANIM_FALL_RTL },
    { ANIM_FLOAT,   ANIM_FLOAT_RTL },
    { ANIM_SPLAT,   ANIM_SPLAT },
    { ANIM_EXIT,    ANIM_EXIT },
    { ANIM_FRY,     ANIM_FRY },
    { ANIM_BLOCK,   ANIM_BLOCK },
    { ANIM_SHRUG,   ANIM_SHRUG_RTL },
    { ANIM_OHNO,    ANIM_OHNO },
    { ANIM_EXPLODE, ANIM_EXPLODE }
};

static const char *actionNames[BA_COUNT] = {
    "", "Walker", "Jumper", "Digger", "Climber", "Drowner", "Hoister",
    "Builder", "Basher", "Miner", "Faller", "Floater", "Splatter", "Exiter",
    "Frier", "Blocker", "Shrugger", "Ohnoer", "Bomber"
};

static const BYTE particleColors[16] = {
    4, 15, 14, 13, 12, 11, 10, 9, 8, 11, 10, 9, 8, 7, 6, 2
};

static const int buttonSkill[BTN_COUNT] = {
    -1, -1, SKILL_CLIMBER, SKILL_FLOATER, SKILL_BOMBER, SKILL_BLOCKER,
    SKILL_BUILDER, SKILL_BASHER, SKILL_MINER, SKILL_DIGGER, -1, -1
};

static Level *level;
static Lemming lems[MAX_LEMMINGS];
static int numLems;
static ObjInfo objs[MAX_LEVEL_OBJECTS];
static int numObjs;
static int entryTable[4];
static BYTE objMap[OM_W * OM_H];
static signed char particles[PARTICLE_FRAMES][PARTICLE_COUNT][2];

static int iteration;
static int clockFrame;
static int minutes;
static int seconds;
static int released;
static int lemmingsOut;
static int lemmingsIn;
static int lemmingsRemoved;
static int maxNumLemmings;
static int nextLemmingCountdown;
static int entriesOpened;
static int releaseRate;
static int skillCount[NUM_SKILLS];
static int selectedButton;
static int speedUp;
static int slowDown;
static int instRate;
static int paused;
static int fastForward;
static int nuking;
static int nukeAssigning;
static int nukeIndex;
static int particleFinishTimer;
static int finished;
static int timeUp;
static int soundToPlay;
static int scrollX;
static int scrollDir;
static int keyScroll;
static int cursorX;
static int cursorY;
static int cursorInView;
static int rightHeld;
static int lastNonPrio;
static int hitCount;
static int hitLemming;
static DWORD lastFrameTime;
static DWORD lastScrollTime;
static DWORD lastNukeKey;
static char infoLine[41];
static GameResult result;

/* ------------------------------------------------------------------ */
/* world and object map                                               */

static int hasPixel(int x, int y) {
    if (x < 0 || y < 0 || x >= WORLD_W || y >= WORLD_H)
        return 0;
    return levelWorld[y * WORLD_W + x] != 0;
}

static int hasPixelClipY(int x, int y, int minY) {
    if (y >= minY)
        return hasPixel(x, y);
    return hasPixel(x, minY);
}

static int removePixel(int x, int y) {
    if (x < 0 || y < 0 || x >= WORLD_W || y >= WORLD_H)
        return 0;
    levelWorld[y * WORLD_W + x] = 0;
    return 1;
}

static int readObjMap(int x, int y) {
    x = (x & ~3) / 4 + OM_ADD;
    y = (y & ~3) / 4 + OM_ADD;
    if (x < 0 || y < 0 || x >= OM_W || y >= OM_H)
        return DOM_NONE;
    return objMap[y * OM_W + x];
}

static int writeObjMap(int x, int y, int value) {
    x = (x & ~3) / 4 + OM_ADD;
    y = (y & ~3) / 4 + OM_ADD;
    if (x < 0 || y < 0 || x >= OM_W || y >= OM_H)
        return 0;
    objMap[y * OM_W + x] = (BYTE)value;
    return 1;
}

static int applyMask(BYTE *mask, int w, int h, int x, int y) {
    int mx;
    int my;

    for (my = 0; my < h; my++)
        for (mx = 0; mx < w; mx++)
            if (mask[my * w + mx])
                removePixel(x + mx, y + my);
    return 1;
}

static int initObjectMap(int dummy) {
    int i;
    int x;
    int y;
    int v;
    int left;
    int top;
    LevelSteel *s;
    ObjInfo *o;

    memset(objMap, DOM_NONE, sizeof(objMap));
    for (i = 0; i < level->numSteel; i++) {
        s = &level->steel[i];
        for (y = s->top; y < s->top + s->height; y++)
            for (x = s->left; x < s->left + s->width; x++)
                writeObjMap(x, y, DOM_STEEL);
    }
    for (i = 0; i < numObjs; i++) {
        o = &objs[i];
        if (o->obj->fake || o->meta->triggerEffect == OTE_NONE)
            continue;
        v = o->meta->triggerEffect == OTE_TRAP ? i : o->meta->triggerEffect + 128;
        left = (o->obj->left & ~3) + o->meta->triggerLeft;
        top = (o->obj->top & ~3) + o->meta->triggerTop;
        for (y = top; y < top + o->meta->triggerHeight; y++)
            for (x = left; x < left + o->meta->triggerWidth; x++)
                writeObjMap(x, y, v);
    }
    return 1;
}

/* ------------------------------------------------------------------ */
/* lemming state                                                      */

static int cue(int sound) {
    if (sound < 0 || soundToPlay == SFX_ASSIGN_SKILL)
        return 0;
    soundToPlay = sound;
    return 1;
}

static int trapSound(int dosSound) {
    switch (dosSound) {
    case 9:  return SFX_ROPETRAP;
    case 7:  return SFX_SQUISHINGTRAP;
    case 14: return SFX_TENTON;
    case 15: return SFX_BEARTRAP;
    case 6:  return SFX_ELECTROTRAP;
    case 13: return SFX_SPINNINGTRAP;
    }
    return -1;
}

static int setAnim(Lemming *l, int action) {
    Animation *a;

    l->anim = animIndex[action][l->dx < 0 ? 1 : 0];
    a = spriteGetAnim(l->anim);
    l->maxFrame = a->numFrames - 1;
    l->loop = a->loop;
    l->frameTopDy = -a->footY;
    l->frameLeftDx = -a->footX;
    return 1;
}

static int saveMap(Lemming *l) {
    int i;

    for (i = 0; i < 9; i++)
        l->savedMap[i] = (BYTE)readObjMap(l->x + (i % 3 - 1) * 4,
                                          l->y - 6 + (i / 3) * 4);
    return 1;
}

static int restoreMap(Lemming *l) {
    int i;

    for (i = 0; i < 9; i++)
        writeObjMap(l->x + (i % 3 - 1) * 4, l->y - 6 + (i / 3) * 4,
                    l->savedMap[i]);
    return 1;
}

static int setBlockerField(Lemming *l) {
    int row;
    int y;

    for (row = 0; row < 3; row++) {
        y = l->y - 6 + row * 4;
        writeObjMap(l->x - 4, y, DOM_FORCELEFT);
        writeObjMap(l->x, y, DOM_BLOCKER);
        writeObjMap(l->x + 4, y, DOM_FORCERIGHT);
    }
    return 1;
}

static int overlapsField(Lemming *l) {
    int i;
    int v;

    for (i = 0; i < 9; i++) {
        v = readObjMap(l->x + (i % 3 - 1) * 4, l->y - 6 + (i / 3) * 4);
        if (v == DOM_FORCELEFT || v == DOM_BLOCKER || v == DOM_FORCERIGHT)
            return 1;
    }
    return 0;
}

static int transition(Lemming *l, int action, int doTurn) {
    if (l->action == action && !doTurn)
        return 0;
    if (doTurn)
        l->dx = -l->dx;
    setAnim(l, action);
    if (l->action == action)
        return 0;
    l->action = action;
    l->frame = 0;
    l->endOfAnim = 0;
    l->fallen = 0;
    l->bricksLeft = 0;
    switch (action) {
    case BA_SPLATTING:
        l->explosionTimer = 0;
        l->dx = 0;
        cue(SFX_SPLAT);
        break;
    case BA_BLOCKING:
        l->isBlocking = 1;
        saveMap(l);
        setBlockerField(l);
        break;
    case BA_EXITING:
        cue(SFX_YIPPEE);
        break;
    case BA_DIGGING:
        l->isNewDigger = 1;
        break;
    case BA_FALLING:
        l->fallen = 3;
        break;
    case BA_BUILDING:
        l->bricksLeft = 12;
        break;
    case BA_OHNOING:
        cue(SFX_OHNO);
        break;
    case BA_EXPLODING:
        cue(SFX_EXPLOSION);
        break;
    case BA_FLOATING:
        l->floatIndex = 0;
        break;
    case BA_MINING:
        l->y++;
        break;
    }
    return 1;
}

static int turnAround(Lemming *l) {
    l->dx = -l->dx;
    return setAnim(l, l->action);
}

static int removeLemming(Lemming *l) {
    l->removed = 1;
    lemmingsOut--;
    lemmingsRemoved++;
    return 1;
}

static int checkTopBoundary(Lemming *l) {
    if (l->y + l->frameTopDy >= HEAD_MIN_Y)
        return 0;
    l->y = HEAD_MIN_Y - 2 - l->frameTopDy;
    turnAround(l);
    if (l->action == BA_JUMPING)
        transition(l, BA_WALKING, 0);
    return 1;
}

static int digOneRow(Lemming *l, int y) {
    int n;
    int x;
    int dug;

    dug = 0;
    if (y < 0)
        y = 0;
    x = l->x - 4;
    for (n = 0; n < 9; n++, x++) {
        if (!hasPixel(x, y))
            continue;
        removePixel(x, y);
        dug = 1;
    }
    return dug;
}

static int layBrick(Lemming *l) {
    int x;
    int n;
    int y;

    x = l->dx == 1 ? l->x : l->x - 4;
    y = l->y - 1;
    if (y < 0 || y >= WORLD_H)
        return 0;
    for (n = 0; n < 6; n++, x++) {
        if (x < 0 || x >= WORLD_W)
            continue;
        if (!levelWorld[y * WORLD_W + x])
            levelWorld[y * WORLD_W + x] = PAL_TERRAIN + 7;
    }
    return 1;
}

/* ------------------------------------------------------------------ */
/* action handlers: return 1 if interactive objects must be checked   */

static int handleWalking(Lemming *l) {
    int dy;
    int newY;

    l->x += l->dx;
    if (l->x < LEMMING_MIN_X || l->x > LEMMING_MAX_X) {
        turnAround(l);
        return 1;
    }
    if (hasPixelClipY(l->x, l->y, 0)) {
        dy = 0;
        newY = l->y;
        while (dy <= 6 && hasPixelClipY(l->x, newY - 1, -dy - 1)) {
            dy++;
            newY--;
        }
        if (dy > 6) {
            if (l->isClimber)
                transition(l, BA_CLIMBING, 0);
            else
                turnAround(l);
            return 1;
        }
        if (dy >= 3) {
            transition(l, BA_JUMPING, 0);
            newY = l->y - 2;
        }
        l->y = newY;
        checkTopBoundary(l);
        return 1;
    }
    for (dy = 1; dy <= 3; dy++) {
        l->y++;
        if (hasPixelClipY(l->x, l->y, dy))
            break;
    }
    if (dy > 3) {
        l->y++;
        transition(l, BA_FALLING, 0);
    }
    if (l->y > LEMMING_MAX_Y) {
        removeLemming(l);
        return 0;
    }
    return 1;
}

static int handleJumping(Lemming *l) {
    int dy;

    dy = 0;
    while (dy < 2 && hasPixelClipY(l->x, l->y - 1, -dy - 1)) {
        dy++;
        l->y--;
    }
    if (dy < 2)
        transition(l, BA_WALKING, 0);
    checkTopBoundary(l);
    return 1;
}

static int handleDigging(Lemming *l) {
    int y;

    if (l->isNewDigger) {
        digOneRow(l, l->y - 2);
        digOneRow(l, l->y - 1);
        l->isNewDigger = 0;
    } else {
        l->frame++;
        if (l->frame >= 16)
            l->frame -= 16;
    }
    if (l->frame != 0 && l->frame != 8)
        return 0;
    y = l->y;
    l->y++;
    if (l->y > LEMMING_MAX_Y) {
        removeLemming(l);
        return 0;
    }
    if (!digOneRow(l, y)) {
        transition(l, BA_FALLING, 0);
        return 1;
    }
    if (readObjMap(l->x, l->y) == DOM_STEEL) {
        cue(SFX_HITS_STEEL);
        transition(l, BA_WALKING, 0);
    }
    return 1;
}

static int handleClimbing(Lemming *l) {
    if (l->frame <= 3) {
        if (!hasPixelClipY(l->x, l->y - 7 - l->frame, 0)) {
            l->y = l->y - l->frame + 2;
            transition(l, BA_HOISTING, 0);
            checkTopBoundary(l);
        }
        return 1;
    }
    l->y--;
    if (l->y + l->frameTopDy < HEAD_MIN_Y ||
        hasPixelClipY(l->x - l->dx, l->y - 8, -8)) {
        transition(l, BA_FALLING, 1);
        l->x += l->dx * 2;
    }
    return 1;
}

static int handleDrowning(Lemming *l) {
    if (l->endOfAnim)
        removeLemming(l);
    else if (!hasPixel(l->x + 8 * l->dx, l->y))
        l->x += l->dx;
    return 0;
}

static int handleHoisting(Lemming *l) {
    if (l->frame <= 4) {
        l->y -= 2;
        checkTopBoundary(l);
        return 1;
    }
    if (!l->endOfAnim)
        return 0;
    transition(l, BA_WALKING, 0);
    checkTopBoundary(l);
    return 1;
}

static int builderStop(Lemming *l, int action, int doTurn) {
    transition(l, action, doTurn);
    checkTopBoundary(l);
    return 1;
}

static int handleBuilding(Lemming *l) {
    if (l->frame == 10 && l->bricksLeft <= 3)
        cue(SFX_BUILDER_WARNING);
    if (l->frame == 9 || (l->frame == 10 && l->bricksLeft == 9)) {
        layBrick(l);
        return 0;
    }
    if (l->frame != 0)
        return 1;
    l->x += l->dx;
    l->y--;
    if (l->x <= LEMMING_MIN_X || l->x > LEMMING_MAX_X ||
        hasPixelClipY(l->x, l->y - 1, -1))
        return builderStop(l, BA_WALKING, 1);
    l->x += l->dx;
    if (hasPixelClipY(l->x, l->y - 1, -1))
        return builderStop(l, BA_WALKING, 1);
    l->bricksLeft--;
    if (l->bricksLeft == 0)
        return builderStop(l, BA_SHRUGGING, 0);
    if (hasPixelClipY(l->x + l->dx + l->dx, l->y - 9, -9) ||
        l->x <= LEMMING_MIN_X || l->x > LEMMING_MAX_X)
        return builderStop(l, BA_WALKING, 1);
    if (l->y + l->frameTopDy < HEAD_MIN_Y)
        return builderStop(l, BA_WALKING, 0);
    return 1;
}

static int wallBlocks(Lemming *l, int obj) {
    if (obj == DOM_STEEL)
        return 1;
    if (obj == DOM_ONEWAYLEFT && l->dx != -1)
        return 1;
    if (obj == DOM_ONEWAYRIGHT && l->dx != 1)
        return 1;
    return 0;
}

static int handleBashing(Lemming *l) {
    int index;
    int dy;
    int n;
    int x;
    int front;

    index = l->frame;
    if (index >= 16)
        index -= 16;
    if (index >= 11 && index <= 15) {
        l->x += l->dx;
        if (l->x < LEMMING_MIN_X || l->x > LEMMING_MAX_X) {
            transition(l, BA_WALKING, 1);
            return 1;
        }
        dy = 0;
        while (dy < 3 && !hasPixelClipY(l->x, l->y, dy)) {
            dy++;
            l->y++;
        }
        if (dy == 3) {
            transition(l, BA_FALLING, 0);
            return 1;
        }
        front = readObjMap(l->x + l->dx * 8, l->y - 8);
        if (front == DOM_STEEL)
            cue(SFX_HITS_STEEL);
        if (wallBlocks(l, front))
            transition(l, BA_WALKING, 1);
        return 1;
    }
    if (index < 2 || index > 5)
        return 0;
    applyMask(spriteGetMask(l->dx < 0 ? MASK_BASH_RTL : MASK_BASH, index - 2),
              16, 10, l->x + l->frameLeftDx, l->y + l->frameTopDy);
    if (l->frame != 5)
        return 0;
    n = 0;
    x = l->x + l->dx * 8;
    while (n < 4 && !hasPixel(x, l->y - 6)) {
        n++;
        x += l->dx;
    }
    if (n == 4)
        transition(l, BA_WALKING, 0);
    return 0;
}

static int handleMining(Lemming *l) {
    int below;

    switch (l->frame) {
    case 1:
        applyMask(spriteGetMask(l->dx < 0 ? MASK_MINE_RTL : MASK_MINE, 0),
                  16, 13, l->x + l->frameLeftDx, l->y + l->frameTopDy);
        return 0;
    case 2:
        applyMask(spriteGetMask(l->dx < 0 ? MASK_MINE_RTL : MASK_MINE, 1),
                  16, 13, l->x + l->dx + l->frameLeftDx,
                  l->y + 1 + l->frameTopDy);
        return 0;
    case 0:
        l->y++;
        if (l->y > LEMMING_MAX_Y) {
            removeLemming(l);
            return 0;
        }
        return 1;
    case 3:
    case 15:
        break;
    default:
        return 0;
    }
    l->x += l->dx;
    if (l->x < LEMMING_MIN_X || l->x > LEMMING_MAX_X) {
        transition(l, BA_WALKING, 1);
        return 1;
    }
    l->x += l->dx;
    if (l->x < LEMMING_MIN_X || l->x > LEMMING_MAX_X) {
        transition(l, BA_WALKING, 1);
        return 1;
    }
    if (l->frame == 3) {
        l->y++;
        if (l->y > LEMMING_MAX_Y) {
            removeLemming(l);
            return 0;
        }
    }
    if (!hasPixelClipY(l->x, l->y, 0)) {
        transition(l, BA_FALLING, 0);
        return 1;
    }
    below = readObjMap(l->x, l->y);
    if (below == DOM_STEEL)
        cue(SFX_HITS_STEEL);
    /* DOS bug: a one way wall pointing right blocks miners both ways */
    if (below == DOM_STEEL || below == DOM_ONEWAYRIGHT ||
        (below == DOM_ONEWAYLEFT && l->dx != -1))
        transition(l, BA_WALKING, 1);
    return 1;
}

static int handleFalling(Lemming *l) {
    int dy;

    if (l->fallen > 16 && l->isFloater) {
        transition(l, BA_FLOATING, 0);
        return 1;
    }
    dy = 0;
    while (dy < 3 && !hasPixelClipY(l->x, l->y, dy)) {
        dy++;
        l->y++;
        if (l->y > LEMMING_MAX_Y) {
            removeLemming(l);
            return 0;
        }
    }
    if (dy == 3) {
        l->fallen += 3;
        return 1;
    }
    if (l->fallen > MAX_FALLDISTANCE) {
        /* returning 1 lets a splatter still reach an exit (DOS bug) */
        transition(l, BA_SPLATTING, 0);
        return 1;
    }
    transition(l, BA_WALKING, 0);
    return 1;
}

static int handleFloating(Lemming *l) {
    int dy;
    int minY;

    l->frame = floatTable[l->floatIndex].frame;
    dy = floatTable[l->floatIndex].dy;
    l->floatIndex++;
    if (l->floatIndex >= 16)
        l->floatIndex = 8;
    if (dy <= 0) {
        l->y += dy;
    } else {
        minY = 0;
        while (dy > 0) {
            if (hasPixelClipY(l->x, l->y, minY)) {
                transition(l, BA_WALKING, 0);
                return 1;
            }
            l->y++;
            dy--;
            minY++;
        }
    }
    if (l->y > LEMMING_MAX_Y) {
        removeLemming(l);
        return 0;
    }
    return 1;
}

static int handleSplatting(Lemming *l) {
    if (l->endOfAnim)
        removeLemming(l);
    return 0;
}

static int handleExiting(Lemming *l) {
    if (!l->endOfAnim)
        return 0;
    removeLemming(l);
    lemmingsIn++;
    return 0;
}

static int handleBlocking(Lemming *l) {
    if (hasPixelClipY(l->x, l->y, 0))
        return 0;
    transition(l, BA_WALKING, 0);
    l->isBlocking = 0;
    restoreMap(l);
    return 0;
}

static int handleShrugging(Lemming *l) {
    if (!l->endOfAnim)
        return 0;
    transition(l, BA_WALKING, 0);
    return 1;
}

static int handleOhNoing(Lemming *l) {
    int dy;

    if (l->endOfAnim) {
        transition(l, BA_EXPLODING, 0);
        return 0;
    }
    dy = 0;
    while (dy < 3 && !hasPixelClipY(l->x, l->y, dy)) {
        dy++;
        l->y++;
    }
    if (l->y > LEMMING_MAX_Y) {
        removeLemming(l);
        return 0;
    }
    return 1;
}

static int handleExploding(Lemming *l) {
    int below;

    if (!l->endOfAnim)
        return 0;
    if (l->isBlocking) {
        l->isBlocking = 0;
        restoreMap(l);
    }
    below = readObjMap(l->x, l->y);
    if (below != DOM_STEEL && below != DOM_WATER)
        applyMask(spriteGetMask(MASK_EXPLODE, 0), 16, 22, l->x - 8, l->y - 14);
    removeLemming(l);
    l->particleTimer = PARTICLE_FRAMECOUNT;
    l->particleFrame = 0;
    particleFinishTimer = PARTICLE_FRAMECOUNT;
    return 0;
}

static int handleLemming(Lemming *l) {
    if (l->action != BA_FLOATING && l->action != BA_DIGGING) {
        if (l->frame < l->maxFrame) {
            l->endOfAnim = 0;
            l->frame++;
        } else {
            l->endOfAnim = 1;
            if (l->loop)
                l->frame = 0;
        }
    }
    switch (l->action) {
    case BA_WALKING:    return handleWalking(l);
    case BA_JUMPING:    return handleJumping(l);
    case BA_DIGGING:    return handleDigging(l);
    case BA_CLIMBING:   return handleClimbing(l);
    case BA_DROWNING:   return handleDrowning(l);
    case BA_HOISTING:   return handleHoisting(l);
    case BA_BUILDING:   return handleBuilding(l);
    case BA_BASHING:    return handleBashing(l);
    case BA_MINING:     return handleMining(l);
    case BA_FALLING:    return handleFalling(l);
    case BA_FLOATING:   return handleFloating(l);
    case BA_SPLATTING:  return handleSplatting(l);
    case BA_EXITING:    return handleExiting(l);
    case BA_VAPORIZING: return handleSplatting(l);
    case BA_BLOCKING:   return handleBlocking(l);
    case BA_SHRUGGING:  return handleShrugging(l);
    case BA_OHNOING:    return handleOhNoing(l);
    case BA_EXPLODING:  return handleExploding(l);
    }
    return 0;
}

static int checkInteractive(Lemming *l) {
    int below;
    ObjInfo *o;

    below = readObjMap(l->x, l->y);
    l->objectBelow = below;
    l->objectInFront = readObjMap(l->x + 8 * l->dx, l->y - 8);
    if (below < 128) {
        if (below >= numObjs)
            return 0;
        o = &objs[below];
        if (o->triggered)
            return 0;
        o->triggered = 1;
        removeLemming(l);
        cue(trapSound(o->meta->sound));
        return 1;
    }
    switch (below) {
    case DOM_EXIT:
        if (l->action != BA_FALLING)
            transition(l, BA_EXITING, 0);
        break;
    case DOM_FORCELEFT:
        if (l->dx > 0)
            turnAround(l);
        break;
    case DOM_FORCERIGHT:
        if (l->dx < 0)
            turnAround(l);
        break;
    case DOM_WATER:
        if (transition(l, BA_DROWNING, 0))
            cue(SFX_DROWNING);
        break;
    case DOM_FIRE:
        if (transition(l, BA_VAPORIZING, 0))
            cue(SFX_VAPORIZING);
        break;
    }
    return 1;
}

static int updateExplosionTimer(Lemming *l) {
    l->explosionTimer--;
    if (l->explosionTimer > 0)
        return 0;
    switch (l->action) {
    case BA_VAPORIZING:
    case BA_DROWNING:
    case BA_FLOATING:
    case BA_FALLING:
        transition(l, BA_EXPLODING, 0);
        break;
    default:
        transition(l, BA_OHNOING, 0);
        break;
    }
    return 1;
}

/* ------------------------------------------------------------------ */
/* skill assignment                                                   */

static int inSet(int action, const int *set) {
    while (*set) {
        if (*set == action)
            return 1;
        set++;
    }
    return 0;
}

static const int setBlocker[] = { BA_WALKING, BA_SHRUGGING, BA_BUILDING,
    BA_BASHING, BA_MINING, BA_DIGGING, 0 };
static const int setBuilder[] = { BA_WALKING, BA_SHRUGGING, BA_BASHING,
    BA_MINING, BA_DIGGING, 0 };
static const int setBasher[] = { BA_WALKING, BA_SHRUGGING, BA_BUILDING,
    BA_MINING, BA_DIGGING, 0 };
static const int setMiner[] = { BA_WALKING, BA_SHRUGGING, BA_BUILDING,
    BA_BASHING, BA_DIGGING, 0 };
static const int setDigger[] = { BA_WALKING, BA_SHRUGGING, BA_BUILDING,
    BA_BASHING, BA_MINING, 0 };

static Lemming *pickLemming(Lemming *l1, Lemming *l2, const int *set) {
    if (l1 && inSet(l1->action, set))
        return l1;
    if (l2 && inSet(l2->action, set))
        return l2;
    return NULL;
}

static int assignSkill(Lemming *l1, Lemming *l2, int skill) {
    Lemming *l;

    if (skillCount[skill] <= 0)
        return 0;
    switch (skill) {
    case SKILL_CLIMBER:
    case SKILL_FLOATER:
        if (l1->action == BA_BLOCKING || l1->action == BA_SPLATTING ||
            l1->action == BA_EXPLODING)
            return 0;
        if (skill == SKILL_CLIMBER) {
            if (l1->isClimber)
                return 0;
            l1->isClimber = 1;
            if (l1->action == BA_SHRUGGING)
                l1->action = BA_WALKING;
        } else {
            if (l1->isFloater)
                return 0;
            l1->isFloater = 1;
        }
        break;
    case SKILL_BOMBER:
        if (l1->explosionTimer != 0 || l1->action == BA_OHNOING ||
            l1->action == BA_EXPLODING || l1->action == BA_VAPORIZING ||
            l1->action == BA_SPLATTING)
            return 0;
        l1->explosionTimer = 79;
        break;
    case SKILL_BLOCKER:
        if (!inSet(l1->action, setBlocker) || overlapsField(l1))
            return 0;
        transition(l1, BA_BLOCKING, 0);
        break;
    case SKILL_BUILDER:
        if (l1->y + l1->frameTopDy < HEAD_MIN_Y)
            return 0;
        l = pickLemming(l1, l2, setBuilder);
        if (!l)
            return 0;
        transition(l, BA_BUILDING, 0);
        break;
    case SKILL_BASHER:
        l = pickLemming(l1, l2, setBasher);
        if (!l)
            return 0;
        if (l->objectInFront == DOM_STEEL)
            cue(SFX_HITS_STEEL);
        if (wallBlocks(l, l->objectInFront))
            return 0;
        transition(l, BA_BASHING, 0);
        break;
    case SKILL_MINER:
        l = pickLemming(l1, l2, setMiner);
        if (!l)
            return 0;
        if (l->objectInFront == DOM_STEEL)
            cue(SFX_HITS_STEEL);
        if (wallBlocks(l, l->objectInFront) || l->objectBelow == DOM_STEEL)
            return 0;
        transition(l, BA_MINING, 0);
        break;
    case SKILL_DIGGER:
        if (l1->objectBelow == DOM_STEEL)
            return 0;
        l = pickLemming(l1, l2, setDigger);
        if (!l)
            return 0;
        transition(l, BA_DIGGING, 0);
        break;
    default:
        return 0;
    }
    skillCount[skill]--;
    cue(SFX_ASSIGN_SKILL);
    return 1;
}

/* returns number of lemmings under the cursor */
static int hitTest(Lemming **l1, Lemming **l2) {
    int i;
    int x;
    int y;
    int count;
    int cx;
    int cy;
    Lemming *l;
    Lemming *prio;
    Lemming *nonPrio;

    *l1 = NULL;
    *l2 = NULL;
    if (!cursorInView)
        return 0;
    cx = cursorX + scrollX - 3;
    cy = cursorY + 2;
    prio = NULL;
    nonPrio = NULL;
    count = 0;
    for (i = 0; i < numLems; i++) {
        l = &lems[i];
        if (l->removed)
            continue;
        x = l->x + l->frameLeftDx;
        y = l->y + l->frameTopDy;
        if (cx < x || cx > x + 12 || cy < y || cy > y + 12)
            continue;
        count++;
        switch (l->action) {
        case BA_BLOCKING:
        case BA_BUILDING:
        case BA_SHRUGGING:
        case BA_BASHING:
        case BA_MINING:
        case BA_DIGGING:
        case BA_OHNOING:
            prio = l;
            break;
        default:
            nonPrio = l;
            break;
        }
    }
    if (nonPrio)
        lastNonPrio = (int)(nonPrio - lems);
    *l1 = (rightHeld || !prio) ? nonPrio : prio;
    *l2 = nonPrio;
    return count;
}

static int processSkillAssignment(int dummy) {
    Lemming *l1;
    Lemming *l2;
    int skill;

    skill = buttonSkill[selectedButton];
    if (skill < 0)
        return 0;
    if (hitTest(&l1, &l2) == 0)
        return 0;
    if (!l1 && lastNonPrio >= 0 && lastNonPrio < numLems)
        l1 = &lems[lastNonPrio];
    if (!l1)
        return 0;
    return assignSkill(l1, l2, skill);
}

/* ------------------------------------------------------------------ */
/* game iteration                                                     */

static int adjustReleaseRate(int delta) {
    int n;

    n = releaseRate + delta;
    if (n < level->releaseRate)
        n = level->releaseRate;
    if (n > 99)
        n = 99;
    releaseRate = n;
    return 1;
}

static int checkAdjustReleaseRate(int dummy) {
    if (speedUp)
        adjustReleaseRate(1);
    else if (slowDown)
        adjustReleaseRate(-1);
    if (instRate)
        adjustReleaseRate(instRate * 100);
    instRate = 0;
    return 1;
}

static int nextCountdown(int dummy) {
    int r;

    r = 99 - releaseRate;
    if (r < 0)
        r += 256;
    return r / 2 + 4;
}

static int incrementIteration(int dummy) {
    int i;

    iteration++;
    clockFrame++;
    if (particleFinishTimer > 0)
        particleFinishTimer--;
    if (clockFrame == 17) {
        clockFrame = 0;
        seconds--;
        if (seconds < 0) {
            minutes--;
            seconds = 59;
        }
    }
    switch (iteration) {
    case 15:
        cue(SFX_LETSGO);
        break;
    case 34:
        cue(SFX_ENTRANCE);
        break;
    case 35:
        entriesOpened = 1;
        for (i = 0; i < numObjs; i++) {
            if (objs[i].obj->id != OID_ENTRY)
                continue;
            objs[i].triggered = 1;
            objs[i].frame = 1;
        }
        break;
    }
    return 1;
}

static int checkReleaseLemming(int dummy) {
    int ix;
    Lemming *l;

    if (!entriesOpened || nuking)
        return 0;
    nextLemmingCountdown--;
    if (nextLemmingCountdown != 0)
        return 0;
    nextLemmingCountdown = nextCountdown(0);
    if (released >= maxNumLemmings || numLems >= MAX_LEMMINGS)
        return 0;
    ix = entryTable[released % 4];
    if (ix < 0)
        return 0;
    l = &lems[numLems++];
    memset(l, 0, sizeof(Lemming));
    l->action = BA_NONE;
    transition(l, BA_FALLING, 0);
    l->x = objs[ix].obj->left + 24;
    l->y = objs[ix].obj->top + 14;
    l->dx = 1;
    l->objectBelow = DOM_NONE;
    l->objectInFront = DOM_NONE;
    released++;
    lemmingsOut++;
    return 1;
}

static int checkLemmings(int dummy) {
    int i;
    Lemming *l;

    for (i = 0; i < numLems; i++) {
        l = &lems[i];
        if (l->particleTimer > 0) {
            l->particleTimer--;
            l->particleFrame++;
        }
        if (l->removed)
            continue;
        if (l->explosionTimer != 0 && updateExplosionTimer(l))
            continue;
        if (handleLemming(l) && !l->removed)
            checkInteractive(l);
    }
    return 1;
}

static int checkUpdateNuking(int dummy) {
    Lemming *l;

    if (!nuking || !nukeAssigning)
        return 0;
    while (nukeIndex < released && lems[nukeIndex].removed)
        nukeIndex++;
    if (nukeIndex > released - 1) {
        nukeAssigning = 0;
        return 0;
    }
    l = &lems[nukeIndex];
    if (l->explosionTimer == 0 && l->action != BA_SPLATTING &&
        l->action != BA_EXPLODING)
        l->explosionTimer = 79;
    nukeIndex++;
    return 1;
}

static int updateObjects(int dummy) {
    int i;
    ObjInfo *o;

    for (i = numObjs - 1; i >= 0; i--) {
        o = &objs[i];
        if (o->triggered || o->meta->animType == OAT_CONTINUOUS)
            o->frame++;
        if (o->frame >= o->meta->frameCount) {
            o->frame = 0;
            o->triggered = 0;
        }
    }
    return 1;
}

static int checkGameFinished(int dummy) {
    if (finished || particleFinishTimer > 0)
        return finished;
    if (minutes <= 0 && seconds <= 0) {
        timeUp = 1;
        return gameFinish(0);
    }
    if (lemmingsIn >= maxNumLemmings || lemmingsRemoved >= maxNumLemmings)
        return gameFinish(0);
    if (nuking && lemmingsOut == 0)
        return gameFinish(0);
    return 0;
}

static int updateLemmings(int dummy) {
    if (finished)
        return 0;
    if (checkGameFinished(0))
        return 0;
    if (!paused)
        checkAdjustReleaseRate(0);
    incrementIteration(0);
    checkReleaseLemming(0);
    checkLemmings(0);
    checkUpdateNuking(0);
    updateObjects(0);
    return 1;
}

/* ------------------------------------------------------------------ */
/* public                                                             */

int gameInit(int dummy) {
    DWORD size;
    BYTE *p;

    p = resLoad(IDR_EXPLODE, &size);
    if (p && size >= sizeof(particles))
        memcpy(particles, p, sizeof(particles));
    else
        memset(particles, -128, sizeof(particles));
    return 1;
}

int gameStart(Level *lv) {
    int i;
    int n;

    level = lv;
    memset(lems, 0, sizeof(lems));
    numLems = 0;
    numObjs = 0;
    n = 0;
    entryTable[0] = entryTable[1] = entryTable[2] = entryTable[3] = -1;
    for (i = 0; i < lv->numObjects; i++) {
        objs[numObjs].obj = &lv->objects[i];
        objs[numObjs].meta = &levelObjMeta[lv->objects[i].id];
        objs[numObjs].frame = objs[numObjs].meta->startFrame;
        objs[numObjs].triggered = 0;
        if (lv->objects[i].id == OID_ENTRY && n < 4)
            entryTable[n++] = numObjs;
        numObjs++;
    }
    switch (n) {
    case 1:
        entryTable[1] = entryTable[2] = entryTable[3] = entryTable[0];
        break;
    case 2:
        entryTable[2] = entryTable[1];
        entryTable[3] = entryTable[0];
        break;
    case 3:
        entryTable[3] = entryTable[1];
        break;
    }
    initObjectMap(0);

    iteration = 0;
    clockFrame = 0;
    minutes = lv->timeLimit;
    seconds = 0;
    released = 0;
    lemmingsOut = 0;
    lemmingsIn = 0;
    lemmingsRemoved = 0;
    maxNumLemmings = lv->lemmingsCount;
    nextLemmingCountdown = 20;
    entriesOpened = 0;
    releaseRate = lv->releaseRate;
    for (i = 0; i < NUM_SKILLS; i++)
        skillCount[i] = lv->skills[i];
    selectedButton = BTN_CLIMBER;
    speedUp = slowDown = instRate = 0;
    paused = fastForward = 0;
    nuking = nukeAssigning = nukeIndex = 0;
    particleFinishTimer = 0;
    finished = timeUp = 0;
    soundToPlay = -1;
    scrollX = lv->screenPos;
    if (scrollX < 0)
        scrollX = 0;
    if (scrollX > MAX_SCROLL)
        scrollX = MAX_SCROLL;
    scrollDir = keyScroll = 0;
    rightHeld = 0;
    lastNonPrio = -1;
    hitCount = 0;
    hitLemming = -1;
    lastFrameTime = lastScrollTime = GetTickCount();
    lastNukeKey = 0;
    memset(&result, 0, sizeof(result));
    return 1;
}

static int doScroll(int dummy) {
    int dir;

    dir = keyScroll ? keyScroll : scrollDir;
    scrollX += dir * 8;
    if (scrollX < 0)
        scrollX = 0;
    if (scrollX > MAX_SCROLL)
        scrollX = MAX_SCROLL;
    return 1;
}

static int updateHit(int dummy) {
    Lemming *l1;
    Lemming *l2;

    hitCount = hitTest(&l1, &l2);
    hitLemming = (hitCount > 0 && l1) ? (int)(l1 - lems) : -1;
    return 1;
}

int gameUpdate(DWORD now) {
    int frameMs;
    int changed;

    changed = 0;
    if (now - lastScrollTime >= SCROLL_MS) {
        lastScrollTime = now;
        doScroll(0);
        if (paused)
            checkAdjustReleaseRate(0);
        changed = 1;
    }
    frameMs = fastForward ? FAST_FRAME_MS : FRAME_MS;
    if (now - lastFrameTime >= (DWORD)frameMs) {
        lastFrameTime = now;
        if (!paused || iteration <= 33) {
            updateLemmings(0);
            if (soundToPlay >= 0)
                soundPlay(soundToPlay);
            soundToPlay = -1;
        }
        changed = 1;
    }
    if (changed)
        updateHit(0);
    return changed;
}

/* ------------------------------------------------------------------ */
/* drawing                                                            */

static int drawObject(BYTE *buf, ObjInfo *o) {
    ObjectMeta *m;
    BYTE *src;
    int x;
    int y;
    int sy;
    int sx;
    int wx;
    int wy;
    int flags;
    BYTE c;
    BYTE *d;

    m = o->meta;
    if (!m->pixels || m->frameCount == 0)
        return 0;
    src = m->pixels + (o->frame % m->frameCount) * m->width * m->height;
    flags = o->obj->flags;
    for (y = 0; y < m->height; y++) {
        wy = o->obj->top + y;
        if (wy < 0 || wy >= VIEW_H)
            continue;
        sy = (flags & ODF_UPSIDEDOWN) ? m->height - 1 - y : y;
        for (x = 0; x < m->width; x++) {
            wx = o->obj->left + x;
            sx = wx - scrollX;
            if (sx < 0 || sx >= GAME_W || wx >= WORLD_W)
                continue;
            c = src[sy * m->width + x];
            if (!c)
                continue;
            d = &buf[wy * GAME_W + sx];
            if ((flags & ODF_ONLYONTERRAIN) && !levelWorld[wy * WORLD_W + wx])
                continue;
            if ((flags & ODF_NOOVERWRITE) && *d)
                continue;
            *d = c;
        }
    }
    return 1;
}

static int drawSprite(BYTE *buf, BYTE *src, int w, int h, int x, int y,
                      int fixedColor) {
    int px;
    int py;
    int sx;
    int sy;
    BYTE c;

    for (py = 0; py < h; py++) {
        sy = y + py;
        if (sy < 0 || sy >= VIEW_H)
            continue;
        for (px = 0; px < w; px++) {
            sx = x + px - scrollX;
            if (sx < 0 || sx >= GAME_W)
                continue;
            c = src[py * w + px];
            if (!c)
                continue;
            buf[sy * GAME_W + sx] = fixedColor ? (BYTE)fixedColor : c;
        }
    }
    return 1;
}

static int drawParticles(BYTE *buf, Lemming *l) {
    int i;
    int x;
    int y;
    signed char *p;

    if (l->particleFrame > 50)
        return 0;
    for (i = 0; i < PARTICLE_COUNT; i++) {
        p = particles[l->particleFrame][i];
        if (p[0] == -128 || p[1] == -128)
            continue;
        x = l->x + p[0] - scrollX;
        y = l->y + p[1];
        if (x < 0 || x >= GAME_W || y < 0 || y >= VIEW_H)
            continue;
        buf[y * GAME_W + x] = particleColors[i % 16];
    }
    return 1;
}

static int drawLemming(BYTE *buf, Lemming *l) {
    Animation *a;
    int digit;

    a = spriteGetAnim(l->anim);
    drawSprite(buf, a->pixels + (l->frame % a->numFrames) * a->width * a->height,
               a->width, a->height, l->x - a->footX, l->y - a->footY, 0);
    if (l->explosionTimer <= 0)
        return 1;
    digit = l->explosionTimer / 16 + 1;
    if (l->explosionTimer % 16 == 0)
        digit--;
    if (digit < 1)
        digit = 1;
    if (digit > 5)
        digit = 5;
    drawSprite(buf, spriteGetMask(MASK_DIGITS, 5 - digit), 8, 8, l->x - 1,
               l->y + l->frameTopDy - 12, 3);
    return 1;
}

static int drawView(BYTE *buf) {
    int y;
    int i;

    for (y = 0; y < VIEW_H; y++)
        memcpy(buf + y * GAME_W, levelWorld + y * WORLD_W + scrollX, GAME_W);
    for (i = 0; i < numObjs; i++)
        if (objs[i].obj->flags & ODF_ONLYONTERRAIN)
            drawObject(buf, &objs[i]);
    for (i = 0; i < numObjs; i++)
        if (!(objs[i].obj->flags & ODF_ONLYONTERRAIN))
            drawObject(buf, &objs[i]);
    for (i = 0; i < numLems; i++) {
        if (!lems[i].removed)
            drawLemming(buf, &lems[i]);
        else if (lems[i].particleTimer > 0)
            drawParticles(buf, &lems[i]);
    }
    return 1;
}

static int putNumber(char *dst, int width, int value, int padLeft, int zero) {
    char tmp[16];
    int len;
    int i;

    wsprintf(tmp, zero ? "%02d" : "%d", value);
    len = lstrlen(tmp);
    for (i = 0; i < width; i++)
        dst[i] = ' ';
    if (len > width)
        len = width;
    if (padLeft)
        memcpy(dst + width - len, tmp, len);
    else
        memcpy(dst, tmp, len);
    return 1;
}

static int buildInfoLine(int dummy) {
    char tmp[32];
    Lemming *l;
    const char *name;
    int pct;
    int len;

    memcpy(infoLine, "              OUT      IN      TIME  -  ", 40);
    infoLine[40] = 0;
    if (hitLemming >= 0) {
        l = &lems[hitLemming];
        name = actionNames[l->action];
        if (l->isClimber && l->isFloater)
            name = "Athlete";
        else if (l->isClimber)
            name = "Climber";
        else if (l->isFloater)
            name = "Floater";
        wsprintf(tmp, "%s %d", name, hitCount);
        len = lstrlen(tmp);
        if (len > 14)
            len = 14;
        memcpy(infoLine, tmp, len);
    }
    putNumber(infoLine + 18, 5, lemmingsOut, 0, 0);
    pct = maxNumLemmings > 0 ? lemmingsIn * 100 / maxNumLemmings : 0;
    wsprintf(tmp, "%d%%", pct);
    len = lstrlen(tmp);
    memset(infoLine + 26, ' ', 5);
    memcpy(infoLine + 26, tmp, len > 5 ? 5 : len);
    putNumber(infoLine + 35, 2, minutes < 0 ? 0 : minutes, 1, 0);
    putNumber(infoLine + 38, 2, seconds < 0 ? 0 : seconds, 1, 1);
    return 1;
}

static int drawInfoLine(BYTE *panel) {
    int i;
    int x;
    int y;
    BYTE *glyph;

    buildInfoLine(0);
    for (i = 0; i < 40; i++) {
        glyph = spriteGetInfoChar(infoLine[i]);
        for (y = 0; y < 16; y++)
            for (x = 0; x < 8; x++)
                panel[y * GAME_W + i * 8 + x] = glyph ? glyph[y * 8 + x] : 0;
    }
    return 1;
}

static int drawSkillNumber(BYTE *panel, int button, int value) {
    int x0;
    int x;
    int y;
    BYTE *left;
    BYTE *right;

    x0 = button * 16 + 4;
    if (value < 0)
        value = 0;
    if (value > 99)
        value = 99;
    if (value == 0) {
        for (y = 17; y < 25; y++)
            memset(panel + y * GAME_W + x0, 3, 8);
        return 1;
    }
    left = spriteGetSkillDigit(value / 10, 1);
    right = spriteGetSkillDigit(value % 10, 0);
    for (y = 0; y < 8; y++) {
        for (x = 0; x < 4; x++)
            panel[(17 + y) * GAME_W + x0 + x] = left[y * 8 + x] ? 3 : 0;
        for (x = 4; x < 8; x++)
            panel[(17 + y) * GAME_W + x0 + x] = right[y * 8 + x] ? 3 : 0;
    }
    return 1;
}

static int frameRect(BYTE *panel, int x0, int y0, int x1, int y1, BYTE c) {
    int x;
    int y;

    for (x = x0; x <= x1; x++) {
        if (x < 0 || x >= GAME_W)
            continue;
        panel[y0 * GAME_W + x] = c;
        panel[y1 * GAME_W + x] = c;
    }
    for (y = y0; y <= y1; y++) {
        if (x0 >= 0 && x0 < GAME_W)
            panel[y * GAME_W + x0] = c;
        if (x1 >= 0 && x1 < GAME_W)
            panel[y * GAME_W + x1] = c;
    }
    return 1;
}

static int drawMinimap(BYTE *panel) {
    int x;
    int y;
    int i;
    int vx;
    BYTE *row;

    for (y = 0; y < MINIMAP_H; y++) {
        row = panel + (MINIMAP_Y + y) * GAME_W + MINIMAP_X;
        for (x = 0; x < MINIMAP_W; x++) {
            if (x * 16 >= WORLD_W) {
                row[x] = 0;
                continue;
            }
            row[x] = levelWorld[(y * 8) * WORLD_W + x * 16] ? 7 : 0;
        }
    }
    for (i = 0; i < numLems; i++) {
        if (lems[i].removed)
            continue;
        x = lems[i].x / 16;
        y = lems[i].y / 8;
        if (x >= 0 && x < MINIMAP_W && y >= 0 && y < MINIMAP_H)
            panel[(MINIMAP_Y + y) * GAME_W + MINIMAP_X + x] = COL_GREEN;
    }
    vx = MINIMAP_X + scrollX / 16;
    frameRect(panel, vx, MINIMAP_Y, vx + 24, MINIMAP_Y + 19, 3);
    return 1;
}

static int drawPanel(BYTE *buf) {
    BYTE *panel;
    int i;
    int x;

    panel = buf + VIEW_H * GAME_W;
    memcpy(panel, spriteGetPanel(0), PANEL_W * PANEL_H);
    drawInfoLine(panel);
    drawSkillNumber(panel, BTN_SLOWER, level->releaseRate);
    drawSkillNumber(panel, BTN_FASTER, releaseRate);
    for (i = 0; i < NUM_SKILLS; i++)
        drawSkillNumber(panel, BTN_CLIMBER + i, skillCount[i]);
    x = 1 + selectedButton * 16;
    frameRect(panel, x, 16, x + 14, 39, 3);
    if (paused) {
        x = 1 + BTN_PAUSE * 16;
        frameRect(panel, x, 16, x + 14, 39, 3);
    }
    drawMinimap(panel);
    return 1;
}

int gameDraw(BYTE *buf) {
    drawView(buf);
    drawPanel(buf);
    return 1;
}

/* ------------------------------------------------------------------ */
/* input                                                              */

static int setButton(int button, int down, int rightClick) {
    switch (button) {
    case BTN_FASTER:
        speedUp = down;
        if (down)
            slowDown = 0;
        if (down && rightClick)
            instRate = 1;
        return 1;
    case BTN_SLOWER:
        slowDown = down;
        if (down)
            speedUp = 0;
        if (down && rightClick)
            instRate = -1;
        return 1;
    case BTN_PAUSE:
        if (!down)
            return 0;
        paused = !paused;
        fastForward = 0;
        return 1;
    case BTN_NUKE:
        if (!down || nuking)
            return 0;
        nuking = 1;
        nukeAssigning = 1;
        maxNumLemmings = released;
        return 1;
    }
    if (!down || button < 0 || button >= BTN_COUNT)
        return 0;
    if (selectedButton != button) {
        selectedButton = button;
        soundPlay(SFX_SKILLBUTTON);
    }
    return 1;
}

static int minimapClick(int x, int y) {
    if (x < MINIMAP_X || x >= MINIMAP_X + MINIMAP_W)
        return 0;
    if (y < VIEW_H + MINIMAP_Y || y >= VIEW_H + MINIMAP_Y + MINIMAP_H)
        return 0;
    scrollX = (x - MINIMAP_X) * 16 - GAME_W / 2;
    if (scrollX < 0)
        scrollX = 0;
    if (scrollX > MAX_SCROLL)
        scrollX = MAX_SCROLL;
    return 1;
}

int gameMouseMove(int x, int y, int buttons) {
    cursorX = x;
    cursorY = y;
    cursorInView = y < VIEW_H;
    rightHeld = (buttons & MBTN_RIGHT) != 0;
    if (x <= 1)
        scrollDir = -1;
    else if (x >= GAME_W - 2)
        scrollDir = 1;
    else
        scrollDir = 0;
    if ((buttons & MBTN_LEFT) && y >= VIEW_H)
        minimapClick(x, y);
    if (paused)
        updateHit(0);
    return 1;
}

int gameMouseDown(int x, int y, int button, int dbl) {
    int b;

    gameMouseMove(x, y, button);
    if (finished)
        return 0;
    if (y < VIEW_H) {
        if (button != MBTN_LEFT || fastForward)
            return 0;
        if (processSkillAssignment(0)) {
            if (soundToPlay >= 0)
                soundPlay(soundToPlay);
            soundToPlay = -1;
        }
        updateHit(0);
        return 1;
    }
    if (minimapClick(x, y))
        return 1;
    if (y < VIEW_H + 16 || y >= VIEW_H + 39 || x < 1)
        return 0;
    b = (x - 1) / 16;
    if (b >= BTN_COUNT || (x - 1) % 16 > 14)
        return 0;
    if (b == BTN_NUKE && !dbl)
        return 0;
    return setButton(b, 1, button == MBTN_RIGHT);
}

int gameMouseUp(int x, int y, int button) {
    rightHeld = 0;
    setButton(BTN_SLOWER, 0, 0);
    setButton(BTN_FASTER, 0, 0);
    return 1;
}

int gameKeyDown(int key) {
    DWORD now;

    if (finished)
        return 0;
    if (key >= VK_F3 && key <= VK_F10) {
        if (!fastForward)
            setButton(BTN_CLIMBER + key - VK_F3, 1, 0);
        return 1;
    }
    switch (key) {
    case VK_F1:
    case VK_SUBTRACT:
    case VK_OEM_MINUS:
        return setButton(BTN_SLOWER, 1, 0);
    case VK_F2:
    case VK_ADD:
    case VK_OEM_PLUS:
        return setButton(BTN_FASTER, 1, 0);
    case VK_F11:
    case 'P':
    case VK_PAUSE:
        return setButton(BTN_PAUSE, 1, 0);
    case VK_F12:
        now = GetTickCount();
        if (now - lastNukeKey < 500)
            setButton(BTN_NUKE, 1, 0);
        lastNukeKey = now;
        return 1;
    case 'F':
        fastForward = !fastForward;
        return 1;
    case VK_LEFT:
        keyScroll = -1;
        return 1;
    case VK_RIGHT:
        keyScroll = 1;
        return 1;
    case VK_ESCAPE:
        return gameFinish(0);
    }
    if (key >= '1' && key <= '8')
        return setButton(BTN_CLIMBER + key - '1', 1, 0);
    return 0;
}

int gameKeyUp(int key) {
    switch (key) {
    case VK_F1:
    case VK_SUBTRACT:
    case VK_OEM_MINUS:
        return setButton(BTN_SLOWER, 0, 0);
    case VK_F2:
    case VK_ADD:
    case VK_OEM_PLUS:
        return setButton(BTN_FASTER, 0, 0);
    case VK_LEFT:
    case VK_RIGHT:
        keyScroll = 0;
        return 1;
    }
    return 0;
}

int gameFinish(int dummy) {
    int count;

    if (finished)
        return 1;
    finished = 1;
    count = maxNumLemmings;
    result.count = count;
    result.rescued = lemmingsIn;
    result.target = level->lemmingsCount ?
        level->rescueCount * 100 / level->lemmingsCount : 0;
    result.done = count ? lemmingsIn * 100 / count : 0;
    result.timeUp = timeUp;
    result.success = result.done >= result.target;
    return 1;
}

int gameIsFinished(int dummy) {
    return finished;
}

GameResult *gameGetResult(int dummy) {
    return &result;
}

int gameCursorOnLemming(int dummy) {
    return cursorInView && hitLemming >= 0;
}
