// What a crash leaves in the session's folder (../Hosted/Session.h): the
// addresses of the calls, from the start of the program, and the last screen.
#include "../Hosted/Host.h"
#include "../Hosted/Session.h"
#include "../Hosted/System.h"
#include "../Hosted/Window.h"

#include <windows.h>
#include <dbghelp.h>

#include <cstdio>
#include <string>

namespace {

std::string g_reportPath;
std::string g_screenPath;

LONG WINAPI onException(EXCEPTION_POINTERS* what)
{
    SetUnhandledExceptionFilter(nullptr);
    std::FILE* file = std::fopen(g_reportPath.c_str(), "w");
    if (file) {
        const DWORD64 base = reinterpret_cast<DWORD64>(GetModuleHandleW(nullptr));
        std::fprintf(file, "Heroes III crashed: exception 0x%08lx at 0x%llx, game clock %u\n\n"
                           "Backtrace, from the start of the program:\n",
                     what->ExceptionRecord->ExceptionCode,
                     reinterpret_cast<DWORD64>(what->ExceptionRecord->ExceptionAddress) - base,
                     platform::host::clockUnread());
        CONTEXT context = *what->ContextRecord;
        STACKFRAME64 frame = {};
        frame.AddrPC.Offset = context.Rip;
        frame.AddrFrame.Offset = context.Rbp;
        frame.AddrStack.Offset = context.Rsp;
        frame.AddrPC.Mode = frame.AddrFrame.Mode = frame.AddrStack.Mode = AddrModeFlat;
        const HANDLE process = GetCurrentProcess();
        SymInitialize(process, nullptr, TRUE);
        for (i32 i = 0; i < 64; ++i) {
            if (!StackWalk64(IMAGE_FILE_MACHINE_AMD64, process, GetCurrentThread(), &frame, &context, nullptr,
                             SymFunctionTableAccess64, SymGetModuleBase64, nullptr) || !frame.AddrPC.Offset)
                break;
            std::fprintf(file, "0x%llx\n", frame.AddrPC.Offset - base);
        }
        std::fclose(file);
    }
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
