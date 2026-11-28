#include "sound.h"
#include "dat.h"
#include "resource.h"
#include <mmsystem.h>

static BYTE *sounds[SFX_COUNT];
static int enabled = 1;

int soundInit(int dummy) {
    int i;
    DWORD size;

    for (i = 0; i < SFX_COUNT; i++) {
        sounds[i] = resLoad(IDR_SFX00 + i, &size);
        if (size < 44)
            sounds[i] = NULL;
    }
    return 1;
}

int soundShutdown(int dummy) {
    sndPlaySound(NULL, 0);
    return 1;
}

int soundPlay(int id) {
    if (!enabled || id < 0 || id >= SFX_COUNT || !sounds[id])
        return 0;
    return sndPlaySound((LPCSTR)sounds[id], SND_ASYNC | SND_MEMORY | SND_NODEFAULT);
}

int soundSetEnabled(int on) {
    enabled = on ? 1 : 0;
    if (!enabled)
        sndPlaySound(NULL, 0);
    return enabled;
}

int soundIsEnabled(int dummy) {
    return enabled;
}
