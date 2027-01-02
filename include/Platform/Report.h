#ifndef HOMM3_PLATFORM_REPORT_H
#define HOMM3_PLATFORM_REPORT_H

#include "Platform/Utf8.h"
#include "PlatformTypes.h"

// What the game was asked to show and could not: a character without a
// glyph, bytes that are no character, text a language lacks. It is reported
// once for each subject, with what and where, and makes an unattended run
// fail (src/Platform/Host.h).
namespace platform {

void PLATFORM_CALL reportProblem(utf8::View subject, utf8::View line);

// A line for the log, once for each subject, that is no failure.
void PLATFORM_CALL noteOnce(utf8::View subject, utf8::View line);

}

#endif
