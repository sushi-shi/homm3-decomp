// global.h - E:\gamedcs\global.h
// Declarations of global.cpp's objects that some unit references and no
// closer owner header declares.
#ifndef HOMM3_GLOBAL_H
#define HOMM3_GLOBAL_H

#include "va.h"

// Dreamcast ?gPalette@@3PAVpalette@@A proves this pointee. InitVars
// clears the pointer, and no observed operation needs a class definition.
class palette;

// homm2's KB timer array survives (DC glTimers: unsigned long[10];
// retail base 0x698998 - button::Select stores slot 2 at 0x6989a0).
// Slot 2's name is the homm2 2.1 KB.h value. UpdateScreen independently
// proves slot 0's adventure-animation role from retail.
#define GLOBAL_ADVENTURE_ANIMATION_TIMER_SLOT 0
#define GLOBAL_BUTTON_REPEAT_TIMER_SLOT 2

DATA(0x00698998) extern unsigned long glTimers[10];

// Retail .bss pointer cell used by both map-extra accessors. The complete
// linearization is ((z * height + y) * width + x), with 16-bit elements.
extern unsigned short* mapExtra;

unsigned short GetMapExtra(int x, int y, int z);
unsigned short* GetMapExtraPtr(int x, int y, int z);

// gGameCommand (0x6976d8) is the main loop's command latch; besides the
// adventure-loop writers (global.cpp), ShowScenInfo latches the restart
// command (107) into it on the campaign brief's 111 reply.
extern int gGameCommand;
extern int giDebugBuildingToBuild;
extern int giScreenScroll;
extern unsigned char giSetupGameType;
extern int gbTextEntryEscaped;
extern palette* gPalette;
extern int gbUseWaveout;

// The adventure-map complete-redraw latch (.bss 0x6989c0). CompleteDraw's
// entry predicate (0x40f3f0) tests it beside gbInReplay
// (advmgr.h), and winmgr's fizzle pair (heroWindowManager::SaveFizzleSourceX
// / ::FizzleForwardX) reads it before touching the screen surface.
extern int bShowIt;
// The combat manager's cycle type, the modal-screen latch (.bss 0x698a18):
// LowerDoor's quick-combat bypass tests it, and ViewWorld parks it at 2 for
// the life of the view-world dialog, which is what kb.cpp's fast-cycle
// guard tests.
extern int giCycleType;

#endif  /* HOMM3_GLOBAL_H */
