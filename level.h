#ifndef LEVEL_H_INCLUDED
#define LEVEL_H_INCLUDED

#include <windows.h>

#define WORLD_W 1584
#define WORLD_H 160

#define NUM_RATINGS 4
#define LEVELS_PER_RATING 30

#define MAX_LEVEL_OBJECTS 32
#define MAX_LEVEL_STEEL 32
#define MAX_OBJ_META 16

/* object drawing flags */
#define ODF_ONLYONTERRAIN 1
#define ODF_UPSIDEDOWN    2
#define ODF_NOOVERWRITE   4

/* object animation types */
#define OAT_NONE       0
#define OAT_TRIGGERED  1
#define OAT_CONTINUOUS 2
#define OAT_ONCE       3

/* object trigger effects */
#define OTE_NONE        0
#define OTE_EXIT        1
#define OTE_TRAP        4
#define OTE_WATER       5
#define OTE_FIRE        6
#define OTE_ONEWAYLEFT  7
#define OTE_ONEWAYRIGHT 8

#define OID_EXIT  0
#define OID_ENTRY 1

/* skill order in the level file */
#define SKILL_CLIMBER 0
#define SKILL_FLOATER 1
#define SKILL_BOMBER  2
#define SKILL_BLOCKER 3
#define SKILL_BUILDER 4
#define SKILL_BASHER  5
#define SKILL_MINER   6
#define SKILL_DIGGER  7
#define NUM_SKILLS    8

typedef struct {
    int left;
    int top;
    int id;
    int flags;
    int fake;
} LevelObject;

typedef struct {
    int left;
    int top;
    int width;
    int height;
} LevelSteel;

typedef struct {
    int animType;
    int startFrame;
    int frameCount;
    int width;
    int height;
    int triggerLeft;
    int triggerTop;
    int triggerWidth;
    int triggerHeight;
    int triggerEffect;
    int sound;
    int previewFrame;
    BYTE *pixels;
} ObjectMeta;

typedef struct {
    int releaseRate;
    int lemmingsCount;
    int rescueCount;
    int timeLimit;
    int skills[NUM_SKILLS];
    int screenPos;
    int graphicSet;
    int graphicSetEx;
    char name[33];
    LevelObject objects[MAX_LEVEL_OBJECTS];
    int numObjects;
    LevelSteel steel[MAX_LEVEL_STEEL];
    int numSteel;
    RGBQUAD palette[16];
} Level;

extern BYTE levelWorld[WORLD_W * WORLD_H];
extern ObjectMeta levelObjMeta[MAX_OBJ_META];

int levelLoad(int rating, int num, Level *lv);
const char *levelRatingName(int rating);

#endif /* LEVEL_H_INCLUDED */
