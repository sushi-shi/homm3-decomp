// What a crash or a signal leaves in the session's folder (Session.h). The
// handler uses only calls that are safe in one.
#include "../Hosted/Host.h"
#include "../Hosted/Session.h"
#include "../Hosted/System.h"
#include "../Hosted/Window.h"
#include "Desktop.h"

#include <cstdint>
#include <cstring>
#include <execinfo.h>
#include <fcntl.h>
#include <signal.h>
#include <unistd.h>

#if defined(__SANITIZE_ADDRESS__)
#define HOMM3_ADDRESS_SANITIZER 1
#elif defined(__has_feature)
#if __has_feature(address_sanitizer)
#define HOMM3_ADDRESS_SANITIZER 1
#endif
#endif

namespace platform::desktop {

void put(i32 descriptor, const char* text)
{
    std::size_t length = std::strlen(text);
    while (length > 0) {
        ssize_t written = write(descriptor, text, length);
        if (written <= 0)
            return;
        text += written;
        length -= static_cast<std::size_t>(written);
    }
}

void putNumber(i32 descriptor, u64 value, u32 base)
{
    char text[32];
    char* at = text + sizeof(text) - 1;
    *at = 0;
    do {
        *--at = "0123456789abcdef"[value % base];
        value /= base;
    } while (value);
    if (base == 16) {
        *--at = 'x';
        *--at = '0';
    }
    put(descriptor, at);
}

namespace {

// The handler has only these.
char g_reportPath[4096];
char g_screenPath[4096];
// A stack of its own, for a crash that ran out of the program's.
char g_stack[1 << 16];

// The screen as a 24-bit BMP, as Window.cpp's saveScreen writes it.
void writeScreen(const char* path)
{
    const std::uint16_t* pixels = window::screen();
    if (!pixels)
        return;
    i32 descriptor = open(path, O_WRONLY | O_CREAT | O_TRUNC, 0644);
    if (descriptor < 0)
        return;
    const i32 rowBytes = window::width() * 3;
    const std::uint32_t imageBytes = rowBytes * window::kHeight;
    u8 header[54] = { 'B', 'M' };
    auto put32 = [&](i32 at, std::uint32_t value) {
        for (i32 i = 0; i < 4; ++i)
            header[at + i] = static_cast<u8>(value >> (8 * i));
    };
    put32(2, 54 + imageBytes);
    put32(10, 54);
    put32(14, 40);
    put32(18, window::width());
    put32(22, window::kHeight);
    header[26] = 1;
    header[28] = 24;
    put32(34, imageBytes);
    if (write(descriptor, header, sizeof(header)) == sizeof(header)) {
        static u8 row[(window::kGameWidth + 2 * window::kMostMargin) * 3];
        for (i32 y = window::kHeight - 1; y >= 0; --y) {
            const std::uint16_t* line = pixels + y * window::width();
            for (i32 x = 0; x < window::width(); ++x) {
                i32 r = (line[x] >> 11) & 0x1f;
                i32 g = (line[x] >> 5) & 0x3f;
                i32 b = line[x] & 0x1f;
                row[x * 3 + 0] = static_cast<u8>((b << 3) | (b >> 2));
                row[x * 3 + 1] = static_cast<u8>((g << 2) | (g >> 4));
                row[x * 3 + 2] = static_cast<u8>((r << 3) | (r >> 2));
            }
            if (write(descriptor, row, rowBytes) != static_cast<ssize_t>(rowBytes))
                break;
        }
    }
    close(descriptor);
}

void onSignal(i32 signal, siginfo_t* info, void*)
{
    const bool fault = signal != SIGTERM && signal != SIGINT && signal != SIGHUP;
    const i32 descriptor = open(g_reportPath, O_WRONLY | O_CREAT | O_TRUNC, 0644);
    if (descriptor >= 0) {
        put(descriptor, fault ? "Heroes III crashed: signal " : "Heroes III was stopped: signal ");
        putNumber(descriptor, static_cast<u32>(signal), 10);
        put(descriptor, " (");
        put(descriptor, strsignal(signal));
        put(descriptor, ")");
        if (fault) {
            put(descriptor, ", address ");
            putNumber(descriptor, reinterpret_cast<std::uintptr_t>(info->si_addr), 16);
        }
        put(descriptor, ", game clock ");
        putNumber(descriptor, host::ticks(), 10);
        put(descriptor, "\n\nBacktrace:\n");
        void* frames[128];
        backtrace_symbols_fd(frames, backtrace(frames, 128), descriptor);
        put(descriptor, "\n");
        describeAddresses(descriptor);
        close(descriptor);
    }
    writeScreen(g_screenPath);
    session::flushRecording();
    put(2, "[homm3] ");
    put(2, fault ? "crashed" : "stopped");
    put(2, "; the session's folder keeps the evidence: ");
    put(2, g_reportPath);
    put(2, "\n");
    // The default action follows: a core dump, or the end of the program.
    struct sigaction standard = {};
    standard.sa_handler = SIG_DFL;
    sigaction(signal, &standard, nullptr);
    raise(signal);
}

}
}

void platform::system::installCrashHandler(const std::string& reportPath,
                                           const std::string& screenPath)
{
    using namespace platform::desktop;
    reportPath.copy(g_reportPath, sizeof(g_reportPath) - 1);
    screenPath.copy(g_screenPath, sizeof(g_screenPath) - 1);

    // backtrace loads its unwinder on first use, which is not safe in a
    // signal handler; use it once now.
    void* frames[4];
    backtrace(frames, 4);

    stack_t alternate = {};
    alternate.ss_sp = g_stack;
    alternate.ss_size = sizeof(g_stack);
    sigaltstack(&alternate, nullptr);

    struct sigaction action = {};
    action.sa_sigaction = onSignal;
    action.sa_flags = SA_SIGINFO | SA_ONSTACK | SA_RESETHAND;
    sigemptyset(&action.sa_mask);
    // AddressSanitizer reports faults itself.
#ifndef HOMM3_ADDRESS_SANITIZER
    for (i32 signal : { SIGSEGV, SIGBUS, SIGFPE, SIGILL, SIGABRT })
        sigaction(signal, &action, nullptr);
#endif
    for (i32 signal : { SIGTERM, SIGINT, SIGHUP })
        sigaction(signal, &action, nullptr);
}
