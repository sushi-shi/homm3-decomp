// global.h - E:\gamedcs\global.h
// Declarations of global.cpp's objects that no other header declares and
// some unit references.
#ifndef HOMM3_GLOBAL_H
#define HOMM3_GLOBAL_H

class palette;

// Original DC names: gGameCommand, giDebugBuildingToBuild, giScreenScroll,
// giSetupGameType, gbTextEntryEscaped, gPalette, gbUseWaveout.
extern int g_gameCommand;
extern int g_pendingTownBuild;
extern int g_screenScroll;
extern unsigned char g_setupGameType;
extern int g_textEntryEscaped;
extern palette* g_palette;
extern int g_useWaveout;

#endif  /* HOMM3_GLOBAL_H */
