// What a session of play leaves behind for the person who reports a
// problem: the input as a replay, the player's files it started from, a
// log and, after a crash, a backtrace and the last screen. C++17,
// platform only.
//
//     <player's folder>/sessions/2026-12-22_17-40-05/
//         input.replay.gz   the session's input (InputReplay.h) and date
//         start/            each file of the player's folder as the
//                           session first found it, if it did not write it
//         session.log       the host's lines: drivers, window, files, errors
//         crash.txt         the signal, a backtrace and the program's maps
//         last-screen.bmp   the screen when the program crashed or was
//                           stopped by a signal
//
// Only the newest sessions are kept. To replay one, copy start/ to an
// empty folder and run the game with HOMM3_USER_DATA naming that folder
// and HOMM3_INPUT_REPLAY naming input.replay.gz (docs/porting.md).
// HOMM3_INPUT_RECORD=off turns sessions and recording off.
#ifndef HOMM3_PLATFORM_SESSION_H
#define HOMM3_PLATFORM_SESSION_H

#include <optional>
#include <string>

#include "fixed_ints.h"

namespace platform::session {

// How many sessions the player's folder keeps, the new one included.
const i32 kKeptSessions = 5;

// Opens a new session folder in the player's folder, removes the oldest
// beyond kKeptSessions and installs the crash handler. Gives the path of
// the recording to write, or nothing if there can be no folder.
std::optional<std::string> startup(const std::string& userRoot);
bool active();
const std::string& folder();

// Writes the video driver and the session's folder to the log.
void describeHost();

// A line for session.log; host::log copies its lines here.
void log(const char* line);

// A file or folder of the player's folder that the game looks at (opens,
// tests or lists) is copied into start/ the first time, unless the
// session wrote it first.
void noteRead(const std::string& hostPath);
void noteWritten(const std::string& hostPath);

// What writes the rest of the recording, for the crash handler.
void setRecordingFlush(void (*flush)());
void flushRecording();

// The end of a normal run.
void finish();

}

#endif
