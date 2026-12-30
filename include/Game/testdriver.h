#ifndef HOMM3_TESTDRIVER_H
#define HOMM3_TESTDRIVER_H

#include "fixed_ints.h"

// The scripted test driver, built with the CMake option HOMM3_TEST_DRIVER.
//
// When the environment variable HOMM3_TEST_SCRIPT names a script, the
// driver plays the user: it gives the game keys and mouse events, waits
// for windows, writes the screen buffer and pieces of game state to files
// and ends the game with an exit code (docs/hd-testing.md). The game's
// clock (GameTime::Get) then counts virtual milliseconds, one for each
// pass through the Windows message pump, so that fades, animations and
// timers repeat exactly whatever the load on the machine. The keyboard and
// mouse of the desktop are ignored.
//
// Without a script every hook returns at once and the game runs as it
// does without the option.
//
//   message pump  ---> TestDriverFrame       the clock advances; queued
//   (Process1WindowsMessage)                 input reaches the game
//
//   input queue   ---> TestDriverInputIdle   the game waits for input:
//   (GetEvent, empty)                        the script runs until it
//                                            waits or queues input
#if HOMM3_TEST_DRIVER
#include <string>
#include <vector>

// A script is running.
bool TestDriverActive();

// The virtual clock, in milliseconds.
u32 TestDriverTime();

// The message pump made one pass.
void TestDriverFrame();

// The game asked for input and found none queued.
void TestDriverInputIdle();

// The seed the script gave the random maps made from now on, or RMG_NO_SEED
// (rmg_request.h) for the time.
i32 TestDriverMapSeed();

// Input from the desktop is dropped while a script runs; the driver's own
// keys and buttons pass.
bool TestDriverRejectsInput();

// The pointer's position on the screen, in screen pixels, while a script
// runs.
bool TestDriverPointer(i32& x, i32& y);

// Something the game does without, and shows no sign of, went wrong: log it
// and let the script fail at its end. From any thread.
void TestDriverFault(const char* what, const char* detail);

// The "setup" command (testsetup.cpp): whether the words are one, and
// carry it out. A window it opens stays open until the script closes it.
bool TestSetupIsKnown(const std::vector<std::string>& words);
bool TestSetup(const std::vector<std::string>& words);

#endif

#endif
