#include "dat.h"
#include <string.h>

static DWORD readBE32(BYTE *p) {
    return ((DWORD)p[0] << 24) | ((DWORD)p[1] << 16) |
           ((DWORD)p[2] << 8) | (DWORD)p[3];
}

BYTE *resLoad(int resId, DWORD *outSize) {
    HRSRC hRes;
    HGLOBAL hData;
    HMODULE hMod;

    *outSize = 0;
    hMod = GetModuleHandle(NULL);
    hRes = FindResource(hMod, MAKEINTRESOURCE(resId), "LEMDATA");
    if (!hRes)
        return NULL;
    hData = LoadResource(hMod, hRes);
    if (!hData)
        return NULL;
    *outSize = SizeofResource(hMod, hRes);
    return (BYTE *)LockResource(hData);
}

int datOpen(DatFile *dat, int resId) {
    DWORD fileSize;
    int pos;
    int total;
    BYTE *h;
    DatPart *p;

    memset(dat, 0, sizeof(DatFile));
    dat->data = resLoad(resId, &fileSize);
    if (!dat->data || fileSize == 0)
        return 0;
    dat->length = (int)fileSize;

    pos = 0;
    while (pos + 10 <= dat->length && dat->numParts < DAT_MAX_PARTS) {
        h = dat->data + pos;
        total = (int)readBE32(h + 6);
        if (total < 10 || pos + total > dat->length)
            break;
        p = &dat->parts[dat->numParts];
        p->initialBufLen = h[0];
        p->checksum = h[1];
        p->decompSize = (int)readBE32(h + 2);
        p->compSize = total - 10;
        p->offset = pos + 10;
        dat->numParts++;
        pos += total;
    }
    return dat->numParts > 0;
}

typedef struct {
    BYTE *data;
    int pos;
    int buffer;
    int bufLen;
} BitReader;

static int brRead(BitReader *br, int bitCount) {
    int result;

    result = 0;
    while (bitCount > 0) {
        if (br->bufLen <= 0) {
            br->pos--;
            br->buffer = br->data[br->pos];
            br->bufLen = 8;
        }
        br->bufLen--;
        result = (result << 1) | (br->buffer & 1);
        br->buffer >>= 1;
        bitCount--;
    }
    return result;
}

static int copyBits(BitReader *br, BYTE *out, int *outPos, int count) {
    while (count > 0 && *outPos > 0) {
        (*outPos)--;
        out[*outPos] = (BYTE)brRead(br, 8);
        count--;
    }
    return 1;
}

static int copyBack(BYTE *out, int *outPos, int count, int offset, int size) {
    while (count > 0 && *outPos > 0) {
        (*outPos)--;
        if (*outPos + offset < size)
            out[*outPos] = out[*outPos + offset];
        count--;
    }
    return 1;
}

int datDecompress(DatFile *dat, int partIndex, BYTE *out, int outSize) {
    DatPart *part;
    BitReader br;
    int outPos;
    int size;
    int count;
    int offset;

    if (partIndex < 0 || partIndex >= dat->numParts)
        return 0;
    part = &dat->parts[partIndex];
    size = part->decompSize;
    if (size > outSize || part->compSize <= 0)
        return 0;

    memset(out, 0, size);
    br.data = dat->data;
    br.pos = part->offset + part->compSize - 1;
    br.buffer = dat->data[br.pos];
    br.bufLen = part->initialBufLen;
    outPos = size;

    while (outPos > 0) {
        if (br.pos <= part->offset && br.bufLen <= 0)
            break;
        if (brRead(&br, 1) == 0) {
            if (brRead(&br, 1) == 0) {
                count = brRead(&br, 3) + 1;
                copyBits(&br, out, &outPos, count);
                continue;
            }
            offset = brRead(&br, 8) + 1;
            copyBack(out, &outPos, 2, offset, size);
            continue;
        }
        switch (brRead(&br, 2)) {
        case 0:
            offset = brRead(&br, 9) + 1;
            copyBack(out, &outPos, 3, offset, size);
            break;
        case 1:
            offset = brRead(&br, 10) + 1;
            copyBack(out, &outPos, 4, offset, size);
            break;
        case 2:
            count = brRead(&br, 8) + 1;
            offset = brRead(&br, 12) + 1;
            copyBack(out, &outPos, count, offset, size);
            break;
        default:
            count = brRead(&br, 8) + 9;
            copyBits(&br, out, &outPos, count);
            break;
        }
    }
    return size;
}

int datLoadPart(int resId, int partIndex, BYTE *out, int outSize) {
    DatFile dat;

    if (!datOpen(&dat, resId))
        return 0;
    return datDecompress(&dat, partIndex, out, outSize);
}
