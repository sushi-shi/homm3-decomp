#ifndef HOMM3_CRASHREPORT_H
#define HOMM3_CRASHREPORT_H

#include "fixed_ints.h"
#include "platform.h"

// The HD edition's crash report. When the game fails it writes beside the
// executable
//
//     HD_CRASH_LOG.TXT   where it failed, how it got there, the map and
//                        the day, the player's settings
//     hd_crash.dmp       a minidump for a debugger, of the whole memory
//                        with Sys.FullDump
//
// and tells the player. Nothing is sent anywhere.

// Write a report for any failure from now on; called once from HDStartUp.
void HDInstallCrashReport();

// The filter of a guard round code that may fail: writes the same report,
// without the message, and lets the guard take over.
//
//     __try { ... } __except (HDReportFailure(GetExceptionInformation())) { ... }
i32 HDReportFailure(EXCEPTION_POINTERS* failure);

#endif
