#ifndef GAME_H_INCLUDED
#define GAME_H_INCLUDED

#include <windows.h>
#include "level.h"

#define GAME_TITLE "Lemmings NT"

/* one game iteration: DOS Lemmings runs at about 17 frames per second */
#define FRAME_MS 60
#define FAST_FRAME_MS 15
#define SCROLL_MS 60

#define VIEW_H 160

/* mouse buttons */
#define MBTN_LEFT  1
#define MBTN_RIGHT 2

typedef struct {
    int count;
    int rescued;
    int target;
    int done;
    int timeUp;
    int success;
} GameResult;

int gameInit(int dummy);
int gameStart(Level *lv);
int gameUpdate(DWORD now);
int gameDraw(BYTE *buf);
int gameMouseMove(int x, int y, int buttons);
int gameMouseDown(int x, int y, int button, int dbl);
int gameMouseUp(int x, int y, int button);
int gameKeyDown(int key);
int gameKeyUp(int key);
int gameIsFinished(int dummy);
int gameFinish(int dummy);
GameResult *gameGetResult(int dummy);
int gameCursorOnLemming(int dummy);

#endif /* GAME_H_INCLUDED */
