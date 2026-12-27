// What a crash leaves in the session's folder (../Session.h): the
// place of the fault and the calls that led to it, counted from the start of
// the program, and the last screen.
#include "../Host.h"
#include "../Session.h"
#include "../System.h"
#include "../Window.h"

#include <windows.h>

#include <cstdint>
#include <cstdio>
#include <iterator>
#include <string>

namespace {

std::string g_reportPath;
std::string g_screenPath;

std::uintptr_t fromStart(const void* address)
{
    return reinterpret_cast<std::uintptr_t>(address)
        - reinterpret_cast<std::uintptr_t>(GetModuleHandleW(nullptr));
}

// Windows calls this on the thread that failed, above the frames that led
// to the fault, so the calls of that thread are still on its stack.
LONG WINAPI onException(EXCEPTION_POINTERS* what)
{
    SetUnhandledExceptionFilter(nullptr);
    if (std::FILE* file = std::fopen(g_reportPath.c_str(), "w")) {
        std::fprintf(file, "Heroes III crashed: exception 0x%08lx at 0x%zx, game clock %u\n\n"
                           "Backtrace, from the start of the program:\n",
                     what->ExceptionRecord->ExceptionCode,
                     fromStart(what->ExceptionRecord->ExceptionAddress),
                     platform::host::clockUnread());
        void* calls[62];
        const USHORT found = CaptureStackBackTrace(0, static_cast<ULONG>(std::size(calls)), calls, nullptr);
        for (USHORT i = 0; i < found; ++i)
            std::fprintf(file, "0x%zx\n", fromStart(calls[i]));
        std::fclose(file);
    }
    platform::window::saveScreen(g_screenPath);
    platform::session::flushRecording();
    return EXCEPTION_CONTINUE_SEARCH;
}

}

void platform::system::installCrashHandler(const std::string& reportPath, const std::string& screenPath)
{
    g_reportPath = reportPath;
    g_screenPath = screenPath;
    SetUnhandledExceptionFilter(onException);
}
