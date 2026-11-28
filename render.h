#ifndef RENDER_H
#define RENDER_H

#include <windows.h>

#define SCREEN_W 640
#define SCREEN_H 400
#define GAME_W 320
#define GAME_H 200

#define MODE_GAME 0
#define MODE_MENU 1

/* palette layout */
#define PAL_LEVEL   0     /* 16 in-level colors */
#define PAL_MENU    16    /* 16 menu colors */
#define COL_GREEN   32    /* minimap lemmings */
#define COL_WHITE   33
#define PAL_USED    34
#define PAL_TERRAIN 128   /* terrain copy of the 16 level colors */

int renderInit(HWND hwnd);
int renderShutdown(HWND hwnd);
int renderSetMode(int mode);
int renderGetMode(int dummy);
BYTE *renderGetBuffer(int dummy);
int renderGetPitch(int dummy);
int renderSetColors(RGBQUAD *colors, int start, int count);
int renderApplyPalette(HWND hwnd);
int renderRealizePalette(HWND hwnd);
int renderFrame(HWND hwnd);
int renderPaint(HWND hwnd, HDC hdc);

#endif
