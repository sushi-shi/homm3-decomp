#ifndef HOMM3_PLATFORM_REPORT_H
#define HOMM3_PLATFORM_REPORT_H

#ifdef _WIN32
#include "platform.h"
#endif

// What the game was asked to show and could not: a character without a
// glyph, bytes that are no character, text a language lacks. It is
// reported once for each subject, with what and where, and makes an
// unattended run fail (src/Platform/Host.h). On Windows the line goes to
// the debugger.
namespace platform {

#ifdef _WIN32

inline void reportProblem(const char*, const char* line)
{
    OutputDebugStringA(line);
    OutputDebugStringA("\n");
}

inline void noteOnce(const char*, const char*) {}

#else

void reportProblem(const char* subject, const char* line);

// A line for the log, once for each subject, that is no failure.
void noteOnce(const char* subject, const char* line);

#endif

}

#endif
