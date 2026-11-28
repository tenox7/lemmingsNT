#ifndef MENU_H_INCLUDED
#define MENU_H_INCLUDED

#include <windows.h>

/* screens */
#define SCR_MENU     0
#define SCR_CODE     1
#define SCR_PREVIEW  2
#define SCR_GAME     3
#define SCR_POSTVIEW 4

/* cursor shapes */
#define CUR_ARROW 0
#define CUR_CROSS 1
#define CUR_BOX   2

/* menu screens are 640x350 drawn at this line of the 640x400 buffer */
#define MENU_Y 25

int menuInit(HWND hwnd);
int menuShutdown(int dummy);
int menuUpdate(DWORD now);
int menuMouseMove(int x, int y, int buttons);
int menuMouseDown(int x, int y, int button, int dbl);
int menuMouseUp(int x, int y, int button);
int menuKeyDown(int key);
int menuKeyUp(int key);
int menuChar(int c);
int menuWantsQuit(int dummy);
int menuCursor(int dummy);

#endif /* MENU_H_INCLUDED */
