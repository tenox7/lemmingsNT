#include "render.h"
#include <string.h>

typedef struct {
    BITMAPINFOHEADER hdr;
    RGBQUAD colors[256];
} DibInfo;

static BYTE pixels[SCREEN_W * SCREEN_H];
static DibInfo dibInfo;
static HPALETTE hPalette = NULL;
static int curMode = MODE_GAME;

int renderInit(HWND hwnd) {
    memset(&dibInfo, 0, sizeof(dibInfo));
    memset(pixels, 0, sizeof(pixels));
    dibInfo.hdr.biSize = sizeof(BITMAPINFOHEADER);
    dibInfo.hdr.biPlanes = 1;
    dibInfo.hdr.biBitCount = 8;
    dibInfo.hdr.biCompression = BI_RGB;
    dibInfo.hdr.biClrUsed = 256;
    renderSetMode(MODE_GAME);
    return renderApplyPalette(hwnd);
}

int renderShutdown(HWND hwnd) {
    if (hPalette)
        DeleteObject(hPalette);
    hPalette = NULL;
    return 1;
}

int renderSetMode(int mode) {
    curMode = mode;
    switch (mode) {
    case MODE_MENU:
        dibInfo.hdr.biWidth = SCREEN_W;
        dibInfo.hdr.biHeight = -SCREEN_H;
        break;
    default:
        dibInfo.hdr.biWidth = GAME_W;
        dibInfo.hdr.biHeight = -GAME_H;
        break;
    }
    return 1;
}

int renderGetMode(int dummy) {
    return curMode;
}

BYTE *renderGetBuffer(int dummy) {
    return pixels;
}

int renderGetPitch(int dummy) {
    if (curMode == MODE_MENU)
        return SCREEN_W;
    return GAME_W;
}

int renderSetColors(RGBQUAD *colors, int start, int count) {
    int i;

    for (i = 0; i < count && start + i < 256; i++) {
        dibInfo.colors[start + i] = colors[i];
        dibInfo.colors[start + i].rgbReserved = 0;
    }
    return 1;
}

int renderApplyPalette(HWND hwnd) {
    struct {
        WORD palVersion;
        WORD palNumEntries;
        PALETTEENTRY entries[256];
    } lp;
    int i;
    int n;
    RGBQUAD *c;

    n = 0;
    for (i = 0; i < 256; i++) {
        if (i >= PAL_USED && i < PAL_TERRAIN)
            continue;
        if (i >= PAL_TERRAIN + 16)
            break;
        c = &dibInfo.colors[i];
        lp.entries[n].peRed = c->rgbRed;
        lp.entries[n].peGreen = c->rgbGreen;
        lp.entries[n].peBlue = c->rgbBlue;
        lp.entries[n].peFlags = 0;
        n++;
    }
    lp.palVersion = 0x300;
    lp.palNumEntries = (WORD)n;

    if (hPalette)
        DeleteObject(hPalette);
    hPalette = CreatePalette((LOGPALETTE *)&lp);
    if (!hPalette)
        return 0;
    renderRealizePalette(hwnd);
    return 1;
}

int renderRealizePalette(HWND hwnd) {
    HDC hdc;
    HPALETTE hOld;
    int changed;

    if (!hPalette)
        return 0;
    hdc = GetDC(hwnd);
    if (!hdc)
        return 0;
    hOld = SelectPalette(hdc, hPalette, FALSE);
    changed = RealizePalette(hdc);
    if (hOld)
        SelectPalette(hdc, hOld, FALSE);
    ReleaseDC(hwnd, hdc);
    if (changed)
        InvalidateRect(hwnd, NULL, FALSE);
    return changed;
}

int renderPaint(HWND hwnd, HDC hdc) {
    RECT rc;
    HPALETTE hOld;
    int srcW;
    int srcH;

    hOld = NULL;
    if (hPalette) {
        hOld = SelectPalette(hdc, hPalette, FALSE);
        RealizePalette(hdc);
    }
    srcW = (int)dibInfo.hdr.biWidth;
    srcH = -(int)dibInfo.hdr.biHeight;
    GetClientRect(hwnd, &rc);
    StretchDIBits(hdc, 0, 0, rc.right, rc.bottom, 0, 0, srcW, srcH,
                  pixels, (BITMAPINFO *)&dibInfo, DIB_RGB_COLORS, SRCCOPY);
    if (hOld)
        SelectPalette(hdc, hOld, FALSE);
    return 1;
}

int renderFrame(HWND hwnd) {
    HDC hdc;

    hdc = GetDC(hwnd);
    if (!hdc)
        return 0;
    renderPaint(hwnd, hdc);
    ReleaseDC(hwnd, hdc);
    return 1;
}
