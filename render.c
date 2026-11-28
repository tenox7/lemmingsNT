#include "render.h"
#include <string.h>

typedef struct {
    BITMAPINFOHEADER hdr;
    RGBQUAD colors[256];
} DibInfo;

/* rows closer than this go into one copy to the window */
#define MERGE_GAP 8

/* DWORD arrays: rows are compared 4 pixels at a time (RISC needs alignment) */
static DWORD pixelData[SCREEN_W * SCREEN_H / 4];
static DWORD shownData[SCREEN_W * SCREEN_H / 4];   /* what the window shows now */
static BYTE *pixels = (BYTE *)pixelData;
static BYTE *shown = (BYTE *)shownData;
static int shownValid = 0;
static DibInfo dibInfo;
static HPALETTE hPalette = NULL;
static int curMode = MODE_GAME;

int renderInit(HWND hwnd) {
    memset(&dibInfo, 0, sizeof(dibInfo));
    memset(pixelData, 0, sizeof(pixelData));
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
    shownValid = 0;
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
    shownValid = 0;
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

/* copy buffer rows y0..y1-1, columns x0..x1-1 to the window */
static int blitRect(HDC hdc, RECT *rc, int x0, int y0, int x1, int y1) {
    int w;
    int h;
    int dx0;
    int dy0;
    int dx1;
    int dy1;
    int lines;
    LONG fullH;

    w = (int)dibInfo.hdr.biWidth;
    h = -(int)dibInfo.hdr.biHeight;
    if (w <= 0 || h <= 0 || x1 <= x0 || y1 <= y0)
        return 0;   /* WM_PAINT can come before renderInit */
    dx0 = x0 * rc->right / w;
    dx1 = x1 * rc->right / w;
    dy0 = y0 * rc->bottom / h;
    dy1 = y1 * rc->bottom / h;
    /* a DIB of only these rows: no top-down source origin to get wrong */
    fullH = dibInfo.hdr.biHeight;
    dibInfo.hdr.biHeight = -(LONG)(y1 - y0);
    lines = StretchDIBits(hdc, dx0, dy0, dx1 - dx0, dy1 - dy0,
                          x0, 0, x1 - x0, y1 - y0, pixels + y0 * w,
                          (BITMAPINFO *)&dibInfo, DIB_RGB_COLORS, SRCCOPY);
    dibInfo.hdr.biHeight = fullH;
    return lines != GDI_ERROR;
}

/* columns of row y that differ from the window: left..right-1 */
static int rowChange(int y, int w, int *left, int *right) {
    DWORD *a;
    DWORD *b;
    int n;
    int l;
    int r;

    n = w / 4;
    a = pixelData + y * n;
    b = shownData + y * n;
    l = 0;
    while (l < n && a[l] == b[l])
        l++;
    if (l == n)
        return 0;
    r = n - 1;
    while (a[r] == b[r])
        r--;
    *left = l * 4;
    *right = r * 4 + 4;
    return 1;
}

static int flushChange(HDC hdc, RECT *rc, RECT *ch) {
    int w;
    int y;

    w = (int)dibInfo.hdr.biWidth;
    blitRect(hdc, rc, ch->left, ch->top, ch->right, ch->bottom);
    for (y = ch->top; y < ch->bottom; y++)
        memcpy(shown + y * w + ch->left, pixels + y * w + ch->left,
               ch->right - ch->left);
    return 1;
}

/* copy to the window only the parts that changed since the last frame */
static int blitChanges(HDC hdc, RECT *rc) {
    RECT ch;
    int w;
    int h;
    int y;
    int l;
    int r;
    int open;

    w = (int)dibInfo.hdr.biWidth;
    h = -(int)dibInfo.hdr.biHeight;
    SetRect(&ch, 0, 0, 0, 0);
    open = 0;
    for (y = 0; y < h; y++) {
        if (!rowChange(y, w, &l, &r)) {
            if (open && y - ch.bottom >= MERGE_GAP) {
                flushChange(hdc, rc, &ch);
                open = 0;
            }
            continue;
        }
        if (!open) {
            SetRect(&ch, l, y, r, y + 1);
            open = 1;
            continue;
        }
        if (l < ch.left)
            ch.left = l;
        if (r > ch.right)
            ch.right = r;
        ch.bottom = y + 1;
    }
    if (open)
        flushChange(hdc, rc, &ch);
    return 1;
}

/* WM_PAINT: the whole picture */
int renderPaint(HWND hwnd, HDC hdc) {
    RECT rc;
    HPALETTE hOld;

    hOld = NULL;
    if (hPalette) {
        hOld = SelectPalette(hdc, hPalette, FALSE);
        RealizePalette(hdc);
    }
    GetClientRect(hwnd, &rc);
    blitRect(hdc, &rc, 0, 0, (int)dibInfo.hdr.biWidth, -(int)dibInfo.hdr.biHeight);
    if (hOld)
        SelectPalette(hdc, hOld, FALSE);
    return 1;
}

int renderFrame(HWND hwnd) {
    HDC hdc;
    HPALETTE hOld;
    RECT rc;
    int w;
    int h;

    hdc = GetDC(hwnd);
    if (!hdc)
        return 0;
    hOld = NULL;
    if (hPalette) {
        hOld = SelectPalette(hdc, hPalette, FALSE);
        RealizePalette(hdc);
    }
    GetClientRect(hwnd, &rc);
    w = (int)dibInfo.hdr.biWidth;
    h = -(int)dibInfo.hdr.biHeight;
    if (shownValid) {
        blitChanges(hdc, &rc);
    } else {
        blitRect(hdc, &rc, 0, 0, w, h);
        memcpy(shown, pixels, w * h);
        shownValid = 1;
    }
    if (hOld)
        SelectPalette(hdc, hOld, FALSE);
    ReleaseDC(hwnd, hdc);
    return 1;
}
