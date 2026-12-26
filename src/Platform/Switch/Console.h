// The console around the program: its folders, its log and what it says
// when the game's files are missing. C++17, platform only.
//
//     sdmc:/switch/homm3/
//         homm3.nro
//         Data/ Maps/ Mp3/     copied from an installed Heroes III Complete
//         log.txt              the host's lines of the last run
//     sdmc:/switch/homm3-saves/
//         <profile>/           of one user of the console (Profile.h)
//             Games/           saved games
//             registry.reg     settings
//             profile.txt      the user's nickname
#ifndef HOMM3_PLATFORM_SWITCH_CONSOLE_H
#define HOMM3_PLATFORM_SWITCH_CONSOLE_H

namespace platform::console {

// Names the folders for host::startup, unless the environment has, and
// sends the error stream to the log. False, once the player has been told,
// when the installed game is not on the card or no user was chosen.
bool prepare();

// Calls the function first thing when the program ends through exit or by
// returning from main. In place of atexit, whose list is full here before
// main starts: newlib keeps 32 functions, and the program's static objects
// take them all. The console closes nothing that a program leaves open.
void beforeExit(void (*function)());

// Tells the player on the screen, with the system's error window.
void showError(const char* text, const char* details);

}

#endif
