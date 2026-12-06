#ifndef HOMM3_GLOBAL_H
#define HOMM3_GLOBAL_H

class palette;

// gGameCommand is the main loop's command latch; besides the
// adventure-loop writers (global.cpp), ShowScenInfo latches the restart
// command (107) into it on the campaign brief's 111 reply.
extern int gGameCommand;
extern int giDebugBuildingToBuild;
extern int giScreenScroll;
extern unsigned char giSetupGameType;
extern int gbTextEntryEscaped;
extern palette* gPalette;
extern int gbUseWaveout;

// The adventure-map complete-redraw latch. CompleteDraw's entry predicate
// tests it beside gbInReplay (advmgr.h), and winmgr's fizzle pair
// (heroWindowManager::SaveFizzleSourceX / ::FizzleForwardX) reads it before
// touching the screen surface.
extern int bShowIt;
// The combat manager's cycle type, the modal-screen latch: LowerDoor's
// quick-combat bypass tests it, and ViewWorld parks it at 2 for the life of
// the view-world dialog, which is what kb.cpp's fast-cycle guard tests.
extern int giCycleType;

#endif
