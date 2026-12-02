// global.h - E:\gamedcs\global.h
// Declarations of global.cpp's objects that some unit references and no
// closer owner header declares.
#ifndef HOMM3_GLOBAL_H
#define HOMM3_GLOBAL_H

class palette;

// Original DC names: gGameCommand, giDebugBuildingToBuild, giScreenScroll,
// giSetupGameType, gbTextEntryEscaped, gPalette, gbUseWaveout, bShowIt,
// giCycleType.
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
// entry predicate (0x40f3f0) tests it beside g_completeDrawMessageBypass
// (advmgr.h), and winmgr's fizzle pair (heroWindowManager::SaveFizzleSourceX
// / ::FizzleForwardX) reads it before touching the screen surface.
extern int bShowIt;
// The combat manager's cycle type, the modal-screen latch (.bss 0x698a18):
// LowerDoor's quick-combat bypass tests it, and ViewWorld parks it at 2 for
// the life of the view-world dialog, which is what kb.cpp's fast-cycle
// guard tests.
extern int giCycleType;

#endif  /* HOMM3_GLOBAL_H */
