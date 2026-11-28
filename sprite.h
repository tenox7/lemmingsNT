#ifndef SPRITE_H_INCLUDED
#define SPRITE_H_INCLUDED

#include <windows.h>

/* lemming animations, MAIN.DAT section 0 order */
#define ANIM_WALK         0
#define ANIM_JUMP         1
#define ANIM_WALK_RTL     2
#define ANIM_JUMP_RTL     3
#define ANIM_DIG          4
#define ANIM_CLIMB        5
#define ANIM_CLIMB_RTL    6
#define ANIM_DROWN        7
#define ANIM_HOIST        8
#define ANIM_HOIST_RTL    9
#define ANIM_BUILD        10
#define ANIM_BUILD_RTL    11
#define ANIM_BASH         12
#define ANIM_BASH_RTL     13
#define ANIM_MINE         14
#define ANIM_MINE_RTL     15
#define ANIM_FALL         16
#define ANIM_FALL_RTL     17
#define ANIM_FLOAT        18
#define ANIM_FLOAT_RTL    19
#define ANIM_SPLAT        20
#define ANIM_EXIT         21
#define ANIM_FRY          22
#define ANIM_BLOCK        23
#define ANIM_SHRUG        24
#define ANIM_SHRUG_RTL    25
#define ANIM_OHNO         26
#define ANIM_EXPLODE      27
#define ANIM_COUNT        28

typedef struct {
    BYTE *pixels;
    int numFrames;
    int width;
    int height;
    int footX;
    int footY;
    int loop;
} Animation;

/* terrain masks, MAIN.DAT section 1 */
#define MASK_BASH       0
#define MASK_BASH_RTL   1
#define MASK_MINE       2
#define MASK_MINE_RTL   3
#define MASK_EXPLODE    4
#define MASK_DIGITS     5

/* menu images, MAIN.DAT sections 3 and 4 */
#define MIMG_BACKGROUND 0
#define MIMG_LOGO       1
#define MIMG_PLAY       2
#define MIMG_CODE       3
#define MIMG_MUSIC      4
#define MIMG_RATING     5
#define MIMG_EXIT       6
#define MIMG_NAV        7
#define MIMG_NOTE       8
#define MIMG_FX         9
#define MIMG_MAYHEM     10
#define MIMG_TAXING     11
#define MIMG_TRICKY     12
#define MIMG_FUN        13
#define MIMG_REEL       14
#define MIMG_COUNT      15

typedef struct {
    BYTE *pixels;
    int width;
    int height;
} Image;

#define PANEL_W 320
#define PANEL_H 40
#define PURPLE_FIRST '!'
#define PURPLE_LAST  '~'
#define SCROLLER_FRAMES 16

int spriteInit(int dummy);
Animation *spriteGetAnim(int animId);
BYTE *spriteGetMask(int type, int frame);
BYTE *spriteGetPanel(int dummy);
BYTE *spriteGetInfoChar(int c);
BYTE *spriteGetSkillDigit(int digit, int left);
Image *spriteGetImage(int id);
BYTE *spriteGetPurpleChar(int c);
BYTE *spriteGetScroller(int right, int frame);

#endif /* SPRITE_H_INCLUDED */
