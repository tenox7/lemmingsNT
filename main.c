#include <windows.h>
#include <mmsystem.h>
#include <string.h>
#include "game.h"
#include "render.h"
#include "sprite.h"
#include "sound.h"
#include "menu.h"

#if defined(_M_ALPHA64) || (defined(_M_ALPHA) && defined(_WIN64))
#define ARCH_NAME "AXP64"
#elif defined(_M_IA64)
#define ARCH_NAME "IA64"
#elif defined(_M_AMD64) || defined(_M_X64)
#define ARCH_NAME "x64"
#elif defined(_M_ARM64)
#define ARCH_NAME "ARM64"
#elif defined(_M_ARM)
#define ARCH_NAME "ARM"
#elif defined(_M_IX86) || defined(_X86_)
#define ARCH_NAME "x86"
#elif defined(_M_MRX000) || defined(_MIPS_) || defined(MIPS)
#define ARCH_NAME "MIPS"
#elif defined(_M_ALPHA) || defined(_ALPHA_)
#define ARCH_NAME "Alpha"
#elif defined(_M_PPC) || defined(_PPC_)
#define ARCH_NAME "PowerPC"
#else
#define ARCH_NAME "Unknown"
#endif

#define CLASS_NAME "LemmingsNT"
#define CUR_SIZE 32
#define CUR_PAT 14
#define IDLE_MS 5

static HWND hwndMain;
static HINSTANCE hInstance;
static HCURSOR cursors[3];
static int curCursor = -1;
static int mouseButtons;

/* DOS game cursors, 14x14, drawn twice as big */
static const char *cursorPat[2][CUR_PAT] = {
    { "......##......", "..............", "......##......",
      "..............", "......##......", "..............",
      "#.#.#.##.#.#.#", "#.#.#.##.#.#.#", "..............",
      "......##......", "..............", "......##......",
      "..............", "......##......" },
    { "####..##..####", "#............#", "#............#",
      "#............#", "..............", "..............",
      "#............#", "#............#", "..............",
      "..............", "#............#", "#............#",
      "#............#", "####..##..####" }
};

static int logMsg(const char *msg) {
    HANDLE f;
    DWORD written;

    f = CreateFile("lemmings.log", GENERIC_WRITE, 0, NULL, OPEN_ALWAYS,
                   FILE_ATTRIBUTE_NORMAL, NULL);
    if (f == INVALID_HANDLE_VALUE)
        return 0;
    SetFilePointer(f, 0, NULL, FILE_END);
    WriteFile(f, msg, (DWORD)lstrlen(msg), &written, NULL);
    WriteFile(f, "\r\n", 2, &written, NULL);
    CloseHandle(f);
    return 1;
}

static HCURSOR makeCursor(int shape) {
    BYTE andPlane[CUR_SIZE * CUR_SIZE / 8];
    BYTE xorPlane[CUR_SIZE * CUR_SIZE / 8];
    int x;
    int y;
    int bit;

    memset(andPlane, 0xFF, sizeof(andPlane));
    memset(xorPlane, 0, sizeof(xorPlane));
    for (y = 0; y < CUR_PAT * 2; y++) {
        for (x = 0; x < CUR_PAT * 2; x++) {
            if (cursorPat[shape][y / 2][x / 2] != '#')
                continue;
            bit = y * CUR_SIZE + x;
            andPlane[bit / 8] &= (BYTE)~(0x80 >> (bit % 8));
            xorPlane[bit / 8] |= (BYTE)(0x80 >> (bit % 8));
        }
    }
    return CreateCursor(hInstance, CUR_PAT, CUR_PAT, CUR_SIZE, CUR_SIZE,
                        andPlane, xorPlane);
}

static int initCursors(int dummy) {
    cursors[CUR_ARROW] = LoadCursor(NULL, IDC_ARROW);
    cursors[CUR_CROSS] = makeCursor(0);
    cursors[CUR_BOX] = makeCursor(1);
    if (!cursors[CUR_CROSS])
        cursors[CUR_CROSS] = LoadCursor(NULL, IDC_CROSS);
    if (!cursors[CUR_BOX])
        cursors[CUR_BOX] = cursors[CUR_CROSS];
    return 1;
}

static int freeCursors(int dummy) {
    if (cursors[CUR_BOX] && cursors[CUR_BOX] != cursors[CUR_CROSS])
        DestroyCursor(cursors[CUR_BOX]);
    if (cursors[CUR_CROSS])
        DestroyCursor(cursors[CUR_CROSS]);
    cursors[CUR_BOX] = cursors[CUR_CROSS] = NULL;
    return 1;
}

static int updateCursor(int force) {
    int c;
    POINT pt;
    RECT rc;

    c = menuCursor(0);
    if (c == curCursor && !force)
        return 0;
    if (!GetCursorPos(&pt))
        return 0;
    ScreenToClient(hwndMain, &pt);
    GetClientRect(hwndMain, &rc);
    if (!PtInRect(&rc, pt))
        return 0;
    curCursor = c;
    SetCursor(cursors[c]);
    return 1;
}

/* window pixels to buffer pixels */
static int mapMouse(LPARAM lParam, int *x, int *y) {
    RECT rc;
    int bw;
    int bh;

    GetClientRect(hwndMain, &rc);
    if (rc.right <= 0 || rc.bottom <= 0)
        return 0;
    bw = renderGetMode(0) == MODE_MENU ? SCREEN_W : GAME_W;
    bh = renderGetMode(0) == MODE_MENU ? SCREEN_H : GAME_H;
    *x = (int)(short)LOWORD(lParam) * bw / rc.right;
    *y = (int)(short)HIWORD(lParam) * bh / rc.bottom;
    return 1;
}

static int buttonsOf(WPARAM wParam) {
    int b;

    b = 0;
    if (wParam & MK_LBUTTON)
        b |= MBTN_LEFT;
    if (wParam & MK_RBUTTON)
        b |= MBTN_RIGHT;
    return b;
}

static int onMouse(UINT msg, WPARAM wParam, LPARAM lParam) {
    int x;
    int y;

    if (!mapMouse(lParam, &x, &y))
        return 0;
    mouseButtons = buttonsOf(wParam);
    switch (msg) {
    case WM_MOUSEMOVE:
        return menuMouseMove(x, y, mouseButtons);
    case WM_LBUTTONDOWN:
    case WM_LBUTTONDBLCLK:
        SetCapture(hwndMain);
        return menuMouseDown(x, y, MBTN_LEFT, msg == WM_LBUTTONDBLCLK);
    case WM_RBUTTONDOWN:
    case WM_RBUTTONDBLCLK:
        SetCapture(hwndMain);
        return menuMouseDown(x, y, MBTN_RIGHT, msg == WM_RBUTTONDBLCLK);
    case WM_LBUTTONUP:
        if (!mouseButtons)
            ReleaseCapture();
        return menuMouseUp(x, y, MBTN_LEFT);
    case WM_RBUTTONUP:
        if (!mouseButtons)
            ReleaseCapture();
        return menuMouseUp(x, y, MBTN_RIGHT);
    }
    return 0;
}

static int onPaint(HWND hwnd) {
    PAINTSTRUCT ps;
    HDC hdc;

    hdc = BeginPaint(hwnd, &ps);
    if (hdc)
        renderPaint(hwnd, hdc);
    EndPaint(hwnd, &ps);
    return 0;
}

LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    switch (msg) {
    case WM_PAINT:
        return onPaint(hwnd);
    case WM_ERASEBKGND:
        return 1;
    case WM_SETCURSOR:
        if (LOWORD(lParam) != HTCLIENT)
            break;
        curCursor = menuCursor(0);
        SetCursor(cursors[curCursor]);
        return TRUE;
    case WM_MOUSEMOVE:
    case WM_LBUTTONDOWN:
    case WM_LBUTTONDBLCLK:
    case WM_RBUTTONDOWN:
    case WM_RBUTTONDBLCLK:
    case WM_LBUTTONUP:
    case WM_RBUTTONUP:
        onMouse(msg, wParam, lParam);
        return 0;
    case WM_SYSKEYDOWN:
        if (wParam != VK_F10)
            break;
        /* fall through: F10 is the digger key, not the menu key */
    case WM_KEYDOWN:
        if (!(lParam & 0x40000000L))
            menuKeyDown((int)wParam);
        return 0;
    case WM_SYSKEYUP:
        if (wParam != VK_F10)
            break;
    case WM_KEYUP:
        menuKeyUp((int)wParam);
        return 0;
    case WM_CHAR:
        menuChar((int)wParam);
        return 0;
    case WM_QUERYNEWPALETTE:
        return renderRealizePalette(hwnd);
    case WM_PALETTECHANGED:
        if ((HWND)wParam != hwnd)
            renderRealizePalette(hwnd);
        return 0;
    case WM_DESTROY:
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProc(hwnd, msg, wParam, lParam);
}

static int createMainWindow(int cmdShow) {
    WNDCLASS wc;
    RECT rc;
    DWORD style;
    char title[64];

    memset(&wc, 0, sizeof(wc));
    wc.style = CS_DBLCLKS;
    wc.lpfnWndProc = WndProc;
    wc.hInstance = hInstance;
    wc.hIcon = LoadIcon(NULL, IDI_APPLICATION);
    wc.hCursor = NULL;
    wc.hbrBackground = (HBRUSH)GetStockObject(BLACK_BRUSH);
    wc.lpszClassName = CLASS_NAME;
    if (!RegisterClass(&wc))
        return 0;

    style = WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX;
    rc.left = 0;
    rc.top = 0;
    rc.right = SCREEN_W;
    rc.bottom = SCREEN_H;
    AdjustWindowRect(&rc, style, FALSE);
    wsprintf(title, "%s %s", GAME_TITLE, ARCH_NAME);
    hwndMain = CreateWindow(CLASS_NAME, title, style, CW_USEDEFAULT,
                            CW_USEDEFAULT, rc.right - rc.left,
                            rc.bottom - rc.top, NULL, NULL, hInstance, NULL);
    if (!hwndMain)
        return 0;
    ShowWindow(hwndMain, cmdShow);
    UpdateWindow(hwndMain);
    return 1;
}

static int initGame(int dummy) {
    if (!renderInit(hwndMain)) {
        logMsg("renderInit failed");
        return 0;
    }
    if (!spriteInit(0)) {
        logMsg("spriteInit failed: MAIN.DAT resource");
        return 0;
    }
    soundInit(0);
    gameInit(0);
    initCursors(0);
    if (!menuInit(hwndMain)) {
        logMsg("menuInit failed");
        return 0;
    }
    renderFrame(hwndMain);
    return 1;
}

static int runLoop(int dummy) {
    MSG msg;
    int running;
    int quitting;

    running = 1;
    quitting = 0;
    msg.wParam = 0;
    while (running) {
        while (PeekMessage(&msg, NULL, 0, 0, PM_REMOVE)) {
            if (msg.message == WM_QUIT) {
                running = 0;
                break;
            }
            TranslateMessage(&msg);
            DispatchMessage(&msg);
        }
        if (!running)
            break;
        if (menuWantsQuit(0) && !quitting) {
            quitting = 1;
            DestroyWindow(hwndMain);
            continue;
        }
        if (!menuUpdate(timeGetTime())) {
            Sleep(IDLE_MS);
            continue;
        }
        renderFrame(hwndMain);
        updateCursor(0);
    }
    return (int)msg.wParam;
}

int WINAPI WinMain(HINSTANCE hInst, HINSTANCE hPrev, LPSTR cmdLine, int cmdShow) {
    int rc;

    hInstance = hInst;
    timeBeginPeriod(1);
    if (!createMainWindow(cmdShow)) {
        logMsg("cannot create window");
        timeEndPeriod(1);
        return 1;
    }
    if (!initGame(0)) {
        DestroyWindow(hwndMain);
        timeEndPeriod(1);
        return 1;
    }
    rc = runLoop(0);
    menuShutdown(0);
    soundShutdown(0);
    freeCursors(0);
    renderShutdown(hwndMain);
    timeEndPeriod(1);
    return rc;
}
