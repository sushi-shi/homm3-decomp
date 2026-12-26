// The browser's turns. The browser handles its events, draws the page and
// feeds the sound device only between calls into the program, and the game
// never returns from its loops. So the program gives the browser a turn
// (Asyncify sets the call stack aside and takes it up again) at the moments
// the game waits, pumps an empty queue or reads the clock. A turn changes
// nothing the game can see; under a replay the host's input is ignored
// anyway.
#include "../Hosted/System.h"

#include <emscripten.h>

#include <cmath>

namespace platform::system {
namespace {

// A turn is due when this long has passed since the last one.
const double kTurnMs = 10.0;
double g_lastTurn = 0;

// A message to the page's own port comes back as the next task of the
// browser's event loop, without the clamp that nested timers get.
EM_ASYNC_JS(void, homm3_browser_turn, (), {
    await new Promise(resolve => {
        const channel = new MessageChannel();
        channel.port1.onmessage = () => resolve();
        channel.port2.postMessage(null);
    });
});

void turn()
{
    homm3_browser_turn();
    g_lastTurn = emscripten_get_now();
}

}

void giveTurn()
{
    if (emscripten_get_now() - g_lastTurn >= kTurnMs)
        turn();
}

// The browser's timers count whole milliseconds and wait one or more, up to
// 4 when they are nested.
void sleepUntil(std::chrono::steady_clock::time_point moment)
{
    const std::chrono::duration<double, std::milli> left = moment - std::chrono::steady_clock::now();
    if (left.count() <= 0) {
        turn();
        return;
    }
    emscripten_sleep(static_cast<u32>(std::ceil(left.count())));
    g_lastTurn = emscripten_get_now();
}

}
