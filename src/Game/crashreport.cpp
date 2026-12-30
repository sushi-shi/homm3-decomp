#include "platform.h"

#include "crashreport.h"

#include <stdarg.h>
#include <stdio.h>
#include <string.h>
#include <string>

#include "game.h"
#include "hdoptions.h"
#include "hdtext.h"
#include "kbwin.h"
#include "prefs.h"
#include "rmg_request.h"
#include "savegame.h"
#include "screengeometry.h"
#include "testdriver.h"

// The report is written after a failure, perhaps of the heap or for want
// of stack. So the paths and the message are made ready beforehand, the
// text goes to the file line by line from a fixed buffer, and a thread of
// its own, with a stack of its own, does the work while the thread that
// failed waits:
//
//     failing thread              report thread
//     CrashFilter
//       ReportFailure  ------->   WriteReport, WriteDump
//       (waits)        <-------   g_written
//       (waits)        <-------   the message, ends
//     the process ends

namespace {

const char kReportName[] = "HD_CRASH_LOG.TXT";
const char kDumpName[] = "hd_crash.dmp";
// Windows gives no thread this id.
const DWORD kNoThread = 0;

char g_reportPath[MAX_PATH];
char g_dumpPath[MAX_PATH];
char g_message[1024];
HANDLE g_written = NULL;

HANDLE g_report = INVALID_HANDLE_VALUE;
EXCEPTION_POINTERS* g_failure = NULL;
DWORD g_failedThread = kNoThread;
DWORD g_reportThread = kNoThread;
bool g_tellPlayer = false;

void Write(const char* format, ...)
{
    static char line[1024];
    va_list arguments;
    va_start(arguments, format);
    i32 length = _vsnprintf(line, sizeof(line), format, arguments);
    va_end(arguments);
    if (length < 0 || length > static_cast<i32>(sizeof(line)))
        length = sizeof(line);
    DWORD written;
    WriteFile(g_report, line, length, &written, NULL);
}

// An address as its module and the offset in it, which a link map
// (HOMM3_LINK_MAP) turns into a function.
void WriteAddress(const char* label, const void* address)
{
    MEMORY_BASIC_INFORMATION region;
    char module[MAX_PATH];
    if (VirtualQuery(address, &region, sizeof(region)) && region.Type == MEM_IMAGE
        && GetModuleFileNameA(static_cast<HMODULE>(region.AllocationBase), module,
                              sizeof(module))) {
        const char* name = strrchr(module, '\\');
        const u32 offset = static_cast<u32>(static_cast<const char*>(address)
                                            - static_cast<const char*>(region.AllocationBase));
        Write("%s%s+0x%X\r\n", label, name ? name + 1 : module, offset);
    } else {
        Write("%s0x%p\r\n", label, address);
    }
}

void WriteException()
{
    // What Windows adds to an access violation: not 0 when the memory was
    // to be written, and the address that could not be reached.
    enum { ACCESS_WRITES, ACCESS_ADDRESS, ACCESS_PARAMETERS };

    const EXCEPTION_RECORD& record = *g_failure->ExceptionRecord;
    Write("  code 0x%08X, thread %u\r\n", record.ExceptionCode, g_failedThread);
    WriteAddress("  at ", record.ExceptionAddress);
    if (record.ExceptionCode == EXCEPTION_ACCESS_VIOLATION
        && record.NumberParameters >= ACCESS_PARAMETERS)
        Write("  %s 0x%08X\r\n",
              record.ExceptionInformation[ACCESS_WRITES] ? "writing" : "reading",
              record.ExceptionInformation[ACCESS_ADDRESS]);
}

void WriteRegisters()
{
    const CONTEXT& context = *g_failure->ContextRecord;
    Write("  eax %08X  ebx %08X  ecx %08X  edx %08X\r\n", context.Eax, context.Ebx,
          context.Ecx, context.Edx);
    Write("  esi %08X  edi %08X  ebp %08X  esp %08X\r\n", context.Esi, context.Edi,
          context.Ebp, context.Esp);
    Write("  eip %08X  flags %08X\r\n", context.Eip, context.EFlags);
}

// The game keeps its frame pointers, so each caller is found through them:
//
//     ebp --> | caller's ebp | return address |
//                  |
//                  +--> | its caller's ebp | return address |
void WriteStack()
{
    enum { CALLERS_FRAME, RETURN_ADDRESS, FRAME_WORDS };
    const i32 deepest = 100;
    const DWORD* frame = reinterpret_cast<const DWORD*>(g_failure->ContextRecord->Ebp);
    for (i32 depth = 0; depth < deepest; ++depth) {
        if (IsBadReadPtr(frame, FRAME_WORDS * sizeof(DWORD)))
            break;
        WriteAddress("  ", reinterpret_cast<const void*>(frame[RETURN_ADDRESS]));
        const DWORD* caller = reinterpret_cast<const DWORD*>(frame[CALLERS_FRAME]);
        if (caller <= frame)
            break;
        frame = caller;
    }
}

void WriteGame()
{
    Write("  screen %d x %d, mode %d, %s, HD+ %s\r\n", gScreen.width, gScreen.height,
          gHDOptions.presentationMode, gConfig.wc.bFullScreen ? "full screen" : "window",
          gHDOptions.hdPlus ? "on" : "off");
    Write("  last random map seed %d\r\n", g_lastRandomMapSeed);
    if (!gpGame) {
        Write("  no game\r\n");
        return;
    }
    Write("  map %.*s\\%.*s\r\n", static_cast<i32>(sizeof(gpGame->sSetup.m_path)),
          gpGame->sSetup.m_path, static_cast<i32>(sizeof(gpGame->sSetup.cFilename)),
          gpGame->sSetup.cFilename);
    Write("  month %d, week %d, day %d\r\n", gpGame->month, gpGame->week, gpGame->day);
    const bool seated = giCurPlayer >= 0 && giCurPlayer < kNumPlayers;
    Write("  current player %d, %s\r\n", giCurPlayer,
          seated && gpGame->player[giCurPlayer].IsHuman() ? "human" : "computer");
    Write("  campaign %s, network game %s\r\n", gbInCampaign ? "yes" : "no",
          gbRemoteOn ? "yes" : "no");
}

void WriteModules()
{
    const char* address = NULL;
    const void* module = NULL;
    MEMORY_BASIC_INFORMATION region;
    while (VirtualQuery(address, &region, sizeof(region))) {
        char path[MAX_PATH];
        if (region.Type == MEM_IMAGE && region.AllocationBase != module) {
            module = region.AllocationBase;
            if (GetModuleFileNameA(static_cast<HMODULE>(region.AllocationBase), path,
                                   sizeof(path)))
                Write("  0x%p %s\r\n", module, path);
        }
        const char* next = static_cast<const char*>(region.BaseAddress) + region.RegionSize;
        if (next <= address)
            break;
        address = next;
    }
}

void WriteSettings()
{
    const std::string settings = gHDOptions.Settings().Text();
    DWORD written;
    WriteFile(g_report, settings.data(), static_cast<DWORD>(settings.size()), &written, NULL);
    Write("\r\n");
}

// A part that cannot be read, because of what the failure left behind,
// ends there; the others follow.
void WriteSection(const char* title, void (*section)())
{
    Write("%s {\r\n", title);
    __try {
        section();
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        Write("  (unreadable)\r\n");
    }
    Write("}\r\n\r\n");
}

void WriteReport()
{
    g_report = CreateFileA(g_reportPath, GENERIC_WRITE, FILE_SHARE_READ, NULL, CREATE_ALWAYS,
                           FILE_ATTRIBUTE_NORMAL, NULL);
    if (g_report == INVALID_HANDLE_VALUE)
        return;
    SYSTEMTIME now;
    GetLocalTime(&now);
    const DWORD windows = GetVersion();
    Write("Heroes of Might and Magic III, crash report\r\n");
    Write("%04d-%02d-%02d %02d:%02d:%02d, Windows %d.%d\r\n\r\n", now.wYear, now.wMonth,
          now.wDay, now.wHour, now.wMinute, now.wSecond, LOBYTE(LOWORD(windows)),
          HIBYTE(LOWORD(windows)));
    WriteSection("Exception", WriteException);
    WriteSection("Registers", WriteRegisters);
    WriteSection("Call stack", WriteStack);
    WriteSection("Game", WriteGame);
    WriteSection("Modules", WriteModules);
    WriteSection("Settings", WriteSettings);
    CloseHandle(g_report);
    g_report = INVALID_HANDLE_VALUE;
}

// dbghelp.dll came with Windows XP; without it there is no dump. The game
// is built with headers older than its types.
void WriteDump()
{
    typedef BOOL(WINAPI * TWriteDump)(HANDLE, DWORD, HANDLE, i32, const void*, const void*,
                                      const void*);
    struct TDumpException {
        DWORD thread;
        EXCEPTION_POINTERS* failure;
        BOOL otherProcess;
    };
    const i32 threadsAndStacks = 0;
    const i32 wholeMemory = 2;

    const HMODULE library = LoadLibraryA("dbghelp.dll");
    if (!library)
        return;
    const TWriteDump writeDump =
        reinterpret_cast<TWriteDump>(GetProcAddress(library, "MiniDumpWriteDump"));
    if (!writeDump)
        return;
    const HANDLE file = CreateFileA(g_dumpPath, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS,
                                    FILE_ATTRIBUTE_NORMAL, NULL);
    if (file == INVALID_HANDLE_VALUE)
        return;
    TDumpException exception;
    exception.thread = g_failedThread;
    exception.failure = g_failure;
    exception.otherProcess = FALSE;
    writeDump(GetCurrentProcess(), GetCurrentProcessId(), file,
              gHDOptions.fullCrashDump ? wholeMemory : threadsAndStacks, &exception, NULL, NULL);
    CloseHandle(file);
}

DWORD WINAPI ReportThread(void*)
{
    g_reportThread = GetCurrentThreadId();
    WriteReport();
    WriteDump();
    SetEvent(g_written);
    if (g_tellPlayer)
        MessageBoxA(NULL, g_message, "Heroes of Might and Magic III",
                    MB_OK | MB_ICONHAND | MB_SYSTEMMODAL);
    return 0;
}

void ReportFailure(EXCEPTION_POINTERS* failure, bool tellPlayer)
{
    enum { NOT_REPORTING, REPORTING };
    static LONG reporting = NOT_REPORTING;
    // A thread that cannot start, because the failure holds a lock of
    // Windows, must not keep the game from ending.
    const DWORD patience = 60000;

    if (InterlockedExchange(&reporting, REPORTING)) {
        // The report itself failed: the process ends. Another thread waits
        // for the process to end.
        if (GetCurrentThreadId() != g_reportThread)
            Sleep(INFINITE);
        return;
    }
    g_failure = failure;
    g_failedThread = GetCurrentThreadId();
    g_tellPlayer = tellPlayer;
    DWORD id;
    const HANDLE thread = CreateThread(NULL, 0, ReportThread, NULL, 0, &id);
    if (thread) {
        if (WaitForSingleObject(g_written, patience) == WAIT_OBJECT_0)
            WaitForSingleObject(thread, INFINITE);
        CloseHandle(thread);
    }
    InterlockedExchange(&reporting, NOT_REPORTING);
}

LONG WINAPI CrashFilter(EXCEPTION_POINTERS* failure)
{
    bool tellPlayer = true;
#if HOMM3_TEST_DRIVER
    // Nobody is there to close the message.
    tellPlayer = !TestDriverActive();
#endif
    ReportFailure(failure, tellPlayer);
    return EXCEPTION_EXECUTE_HANDLER;
}

} // namespace

// HD's message goes on to ask for the report by e-mail; only what comes
// before the report's name is kept.
void HDInstallCrashReport()
{
    if (!gHDOptions.active)
        return;
    const std::string folder =
        gHDOptions.dataFolder.substr(0, gHDOptions.dataFolder.find_last_of('\\') + 1);
    if (folder.length() + sizeof(kReportName) > sizeof(g_reportPath))
        return;
    strcpy(g_reportPath, (folder + kReportName).c_str());
    strcpy(g_dumpPath, (folder + kDumpName).c_str());

    std::string message = HDText("Crash Message", "Critical error occurred.");
    const std::string::size_type name = message.find("HD_CRASH_LOG");
    if (name != std::string::npos) {
        const std::string::size_type line = message.find_last_of('\n', name);
        message.erase(line == std::string::npos ? 0 : line + 1);
    }
    message += "\r\n";
    message += g_reportPath;
    strncpy(g_message, message.c_str(), sizeof(g_message) - 1);

    g_written = CreateEventA(NULL, FALSE, FALSE, NULL);
    if (g_written)
        SetUnhandledExceptionFilter(CrashFilter);
}

i32 HDReportFailure(EXCEPTION_POINTERS* failure)
{
    if (g_written)
        ReportFailure(failure, false);
    return EXCEPTION_EXECUTE_HANDLER;
}
