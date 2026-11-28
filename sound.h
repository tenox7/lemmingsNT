#ifndef SOUND_H_INCLUDED
#define SOUND_H_INCLUDED

#include <windows.h>

#define SFX_BUILDER_WARNING 0
#define SFX_ASSIGN_SKILL    1
#define SFX_YIPPEE          2
#define SFX_SPLAT           3
#define SFX_LETSGO          4
#define SFX_ENTRANCE        5
#define SFX_VAPORIZING      6
#define SFX_DROWNING        7
#define SFX_EXPLOSION       8
#define SFX_HITS_STEEL      9
#define SFX_OHNO            10
#define SFX_SKILLBUTTON     11
#define SFX_ROPETRAP        12
#define SFX_TENTON          13
#define SFX_BEARTRAP        14
#define SFX_ELECTROTRAP     15
#define SFX_SPINNINGTRAP    16
#define SFX_SQUISHINGTRAP   17
#define SFX_COUNT           18

int soundInit(int dummy);
int soundShutdown(int dummy);
int soundPlay(int id);
int soundSetEnabled(int on);
int soundIsEnabled(int dummy);

#endif /* SOUND_H_INCLUDED */
