#ifndef HOMM3_GLOBAL_H
#define HOMM3_GLOBAL_H

#include "va.h"

// InitVars clears this pointer. No local operation needs the class body.
class palette;

// Deadlines in milliseconds. Slot 0 schedules frames for the active
// display, including adventure animations. Buttons and sliders share
// slot 2 for auto-repeat.
#define GLOBAL_ADVENTURE_ANIMATION_TIMER_SLOT 0
#define GLOBAL_BUTTON_REPEAT_TIMER_SLOT 2

DATA(0x00698998) extern unsigned long glTimers[10];

// One unsigned short per map square. Each level stores rows from top
// to bottom, with x increasing to the right.
//
//     z = 0                 z = 1
//     [row 0][row 1] ...    [row 0][row 1] ...
//     ^                     ^
//     0                     MAP_WIDTH * MAP_HEIGHT
//     index = (z * MAP_HEIGHT + y) * MAP_WIDTH + x
extern unsigned short* mapExtra;

unsigned short GetMapExtra(int x, int y, int z);
unsigned short* GetMapExtraPtr(int x, int y, int z);

// The front end reads this command when the adventure loop ends.
// A restart from the campaign briefing takes the same route.
extern int gGameCommand;
extern int giDebugBuildingToBuild;
extern int giScreenScroll;
extern unsigned char giSetupGameType;
extern int gbTextEntryEscaped;
extern palette* gPalette;
extern int gbUseWaveout;

// Controls adventure redraws and the fizzle transition.
extern int bShowIt;
// PollSound uses the combat cycle type to select a faster color-cycle
// rate. View World temporarily sets it to 2 while its dialog is open.
extern int giCycleType;

#endif  /* HOMM3_GLOBAL_H */
