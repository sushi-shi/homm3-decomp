// What the page sees of the program in the browser (web/shell.html).
#include "../Hosted/Window.h"

#include <emscripten.h>
#include <wasi/api.h>

#include <cstdio>

extern "C" {

void homm3_exited(i32 status);
void __funcs_on_exit(void);
[[noreturn]] void __real___wasi_proc_exit(__wasi_exitcode_t status);

// The game's exit, and the end of main (Posix/Main.cpp). Emscripten's own
// exit runs the atexit functions only if nothing asynchronous is pending,
// which with Asyncify's fibers is never, and then from the runtime, where
// they could no longer wait for the game's threads or the browser. So
// they run here, on the game's stack, as on Windows; the page hears of
// the end, and the runtime's exit finds nothing left to do.
[[noreturn]] void __wrap_exit(i32 status)
{
    __funcs_on_exit();
    std::fflush(nullptr);
    homm3_exited(status);
    emscripten_force_exit(status);
    __builtin_unreachable();
}

// _Exit, which a replay's exit line calls, ends at once without the
// atexit functions, as on Linux; the page hears of it too.
[[noreturn]] void __wrap___wasi_proc_exit(__wasi_exitcode_t status)
{
    homm3_exited(static_cast<i32>(status));
    __real___wasi_proc_exit(status);
}

// Writes the game's screen as a BMP file of the browser's file system, as
// a replay's shot line does, for a test that drives the page with real
// input (web/test/browser-test.mjs). The page may call it while the
// program waits for the browser.
EMSCRIPTEN_KEEPALIVE i32 homm3_save_screen(const char* path)
{
    return platform::window::saveScreen(path) ? 1 : 0;
}

}
