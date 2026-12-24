#ifndef HOMM3_PLATFORM_REPORT_H
#define HOMM3_PLATFORM_REPORT_H

#include "PlatformTypes.h"

// What the game was asked to show and could not: a character without a
// glyph, bytes that are no character, text a language lacks. Off Windows
// it is reported once for each subject, with what and where, and makes an
// unattended run fail (src/Platform/Hosted/Host.h). On Windows the line goes to
// the debugger.
namespace platform {

void PLATFORM_CALL reportProblem(const char* subject, const char* line);

// A line for the log, once for each subject, that is no failure. Windows
// has no log.
void PLATFORM_CALL noteOnce(const char* subject, const char* line);

}

#endif
