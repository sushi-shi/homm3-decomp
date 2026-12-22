#ifndef HOMM3_GLOBAL_H
#define HOMM3_GLOBAL_H

// InitVars clears this pointer. No local operation needs the class body.
class palette;

// Deadlines in milliseconds. The active display shares slot 0 for
// animation. In combat it follows the speed setting while slot 8
// keeps the idle animations on a separate 100 ms clock.
#define GLOBAL_ANIMATION_TIMER_SLOT 0
#define GLOBAL_BUTTON_REPEAT_TIMER_SLOT 2
#define GLOBAL_REMOTE_POLL_TIMER_SLOT 5
#define GLOBAL_COLOR_CYCLE_TIMER_SLOT 7
#define GLOBAL_COMBAT_CYCLE_TIMER_SLOT 8
#define GLOBAL_TIMER_COUNT 10

// Buttons and slider arrows share one repeat timer.
enum { BUTTON_REPEAT_DELAY_TICKS = 60 };

extern unsigned long glTimers[GLOBAL_TIMER_COUNT];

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
// Thrown to leave the game in progress at once, from deep inside it (a
// battle): the adventure loop is left as if it had ended with the
// command in gGameCommand. Managers and dialogs on the way close as the
// stack unwinds.
struct TLeaveGame {
    explicit TLeaveGame(int command_) : command(command_) {}
    int command;
};
extern int giDebugBuildingToBuild;
extern int giScreenScroll;
extern unsigned char giSetupGameType;
extern int gbTextEntryEscaped;
extern palette* gPalette;
extern int gbUseWaveout;

// Controls adventure redraws and the fizzle transition.
extern int bShowIt;

// PollSound cycles the map palette every 200 ms, or every 110 ms in
// combat and in the fast mode.
#define COLOR_CYCLE_NORMAL 0
#define COLOR_CYCLE_COMBAT 1
#define COLOR_CYCLE_VIEW_WORLD 2
#define COLOR_CYCLE_FAST 3

extern int giCycleType;

#endif
