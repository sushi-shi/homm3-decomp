#include "FocusInput.h"

#include "../Hosted/Focus.h"
#include "../Hosted/Host.h"
#include "../Hosted/InputReplay.h"
#include "../Hosted/Window.h"
#include "FocusGlow.h"
#include "Handles.h"
#include "Platform/Clock.h"
#include "Platform/Focus.h"

#include <algorithm>
#include <cstdlib>
#include <deque>

namespace platform {
namespace {

using Kind = ReplayAction::Kind;

HWND s_window;
WindowProcedure s_procedure;

struct Message {
    UINT id;
    WPARAM wParam;
    LPARAM lParam;
};
std::deque<Message> s_messages;

// --- The two mice -----------------------------------------------------------------

struct Pointer {
    bool leads = false;
    i32 x = 0;  // inside the window
    i32 y = 0;
};
Pointer s_pointer;
// Where Windows' mouse was when it was last used.
POINT s_mouse;
bool s_mouseUsed = false;

// A mouse on a table that shakes is not used.
const i32 kMouseRests = 2;  // pixels

void place(i32 x, i32 y)
{
    if (!focusLeads && !s_pointer.leads)
        GetCursorPos(&s_mouse);
    s_pointer = { true, x, y };
    // Moves that the game has not seen yet are one, as Windows makes them.
    if (!s_messages.empty() && s_messages.back().id == WM_MOUSEMOVE && !focusLeads)
        s_messages.pop_back();
    s_messages.push_back({ WM_MOUSEMOVE, 0, MAKELPARAM(x, y) });
}

// --- The keys ---------------------------------------------------------------------

// The keys that the focus takes and that it or a gamepad gives. The names are
// SDL's. The game reads the scan codes, of a US keyboard. The keypad sends the
// arrows' without the mark of an extended key, and they stay the game's.
struct Key {
    const char* name;
    i32 virtualKey;
    i32 scan;
    bool extended;
};
const Key kKeys[] = {
    { "Escape", VK_ESCAPE, 0x01, false },
    { "Backspace", VK_BACK, 0x0e, false },
    { "Tab", VK_TAB, 0x0f, false },
    { "Return", VK_RETURN, 0x1c, false },
    { "Keypad Enter", VK_RETURN, 0x1c, true },
    { "Space", VK_SPACE, 0x39, false },
    { "Up", VK_UP, 0x48, true },
    { "PageUp", VK_PRIOR, 0x49, true },
    { "Left", VK_LEFT, 0x4b, true },
    { "Right", VK_RIGHT, 0x4d, true },
    { "Down", VK_DOWN, 0x50, true },
    { "PageDown", VK_NEXT, 0x51, true },
    { "Delete", VK_DELETE, 0x53, true },
    { "1", '1', 0x02, false },
    { "2", '2', 0x03, false },
    { "4", '4', 0x05, false },
    { "B", 'B', 0x30, false },
    { "C", 'C', 0x2e, false },
    { "D", 'D', 0x20, false },
    { "E", 'E', 0x12, false },
    { "H", 'H', 0x23, false },
    { "K", 'K', 0x25, false },
    { "M", 'M', 0x32, false },
    { "O", 'O', 0x18, false },
    { "P", 'P', 0x19, false },
    { "T", 'T', 0x14, false },
    { "U", 'U', 0x16, false },
    { "V", 'V', 0x2f, false },
    { "W", 'W', 0x11, false },
};

const u32 kExtended = 1u << 24;

void pressKey(const ReplayAction& action)
{
    const auto key = std::find_if(std::begin(kKeys), std::end(kKeys),
                                  [&action](const Key& at) { return action.name == at.name; });
    if (key == std::end(kKeys))
        return;
    const bool down = action.kind == Kind::KeyDown;
    // The repeat count, the scan code, the extended key, and for a release that
    // the key was down and goes up. The game does not ask for repetitions.
    const u32 parameter = 1u | static_cast<u32>(key->scan) << 16 | (key->extended ? kExtended : 0u)
        | (down ? 0u : 3u << 30);
    // The character rides above the virtual key (Platform/Keyboard.h).
    const u32 typed = down ? action.typed : 0;
    s_messages.push_back({ static_cast<UINT>(down ? WM_KEYDOWN : WM_KEYUP),
                           static_cast<WPARAM>(key->virtualKey) | typed << 8, static_cast<LPARAM>(parameter) });
}

UINT buttonMessage(Kind kind)
{
    switch (kind) {
    case Kind::LeftDown: return WM_LBUTTONDOWN;
    case Kind::LeftUp: return WM_LBUTTONUP;
    case Kind::RightDown: return WM_RBUTTONDOWN;
    default: return WM_RBUTTONUP;
    }
}

}

// The game sees no difference between a click and the second one of a double
// click.
void giveGame(const ReplayAction& action)
{
    switch (action.kind) {
    case Kind::Move:
        place(action.x, action.y);
        break;
    case Kind::LeftDown:
    case Kind::LeftUp:
    case Kind::RightDown:
    case Kind::RightUp:
        if (!s_pointer.leads || action.x != s_pointer.x || action.y != s_pointer.y)
            place(action.x, action.y);
        s_messages.push_back({ buttonMessage(action.kind), 0, MAKELPARAM(action.x, action.y) });
        break;
    case Kind::KeyDown:
    case Kind::KeyUp:
        pressKey(action);
        break;
    default:
        break;
    }
}

bool takeMouseUse()
{
    const bool used = s_mouseUsed;
    s_mouseUsed = false;
    return used;
}

void startFocus(HWND window, WindowProcedure procedure)
{
    s_window = window;
    s_procedure = procedure;
}

bool handleFocusMessage()
{
    if (s_messages.empty() || !onWindowThread(windowHandle(s_window)))
        return false;
    const Message message = s_messages.front();
    s_messages.pop_front();
    s_procedure(windowHandle(s_window), message.id, message.wParam, message.lParam);
    return true;
}

void keepFocusShown()
{
    if (!s_window || !onWindowThread(windowHandle(s_window)))
        return;
    if (s_messages.empty())
        focus::keep(giveGame);
    showFocusGlow(focus::followFrame());
}

bool takesKey(UINT message, WPARAM wParam, LPARAM lParam)
{
    const bool extended = (lParam & kExtended) != 0;
    const auto key = std::find_if(std::begin(kKeys), std::end(kKeys), [&](const Key& at) {
        return static_cast<WPARAM>(at.virtualKey) == wParam && at.extended == extended;
    });
    if (key == std::end(kKeys))
        return false;
    if (!focusLeads && !s_pointer.leads)
        GetCursorPos(&s_mouse);
    ReplayAction action;
    action.kind = message == WM_KEYDOWN ? Kind::KeyDown : Kind::KeyUp;
    action.name = key->name;
    return focus::key(action, giveGame);
}

void releaseFocusKeys()
{
    for (const Key& key : kKeys) {
        ReplayAction action;
        action.kind = Kind::KeyUp;
        action.name = key.name;
        focus::key(action, giveGame);
    }
}

// Windows sends moves of a mouse that nobody moved, as when a window opens.
bool mouseRests(UINT message)
{
    const bool leads = focusLeads || s_pointer.leads;
    POINT now;
    GetCursorPos(&now);
    if (message == WM_MOUSEMOVE
        && std::max(std::abs(now.x - s_mouse.x), std::abs(now.y - s_mouse.y)) <= (leads ? kMouseRests : 0))
        return leads;
    s_mouse = now;
    s_mouseUsed = true;
    if (leads) {
        s_pointer.leads = false;
        focus::leave();
    }
    return false;
}

bool focusPointer(POINT* position)
{
    if (!s_pointer.leads)
        return false;
    position->x = s_pointer.x;
    position->y = s_pointer.y;
    ClientToScreen(s_window, position);
    return true;
}

// --- For Hosted/Focus.cpp ---------------------------------------------------------

void window::cursorPosition(i32& x, i32& y)
{
    if (s_pointer.leads) {
        x = s_pointer.x;
        y = s_pointer.y;
        return;
    }
    // The mouse may be outside the window.
    POINT position;
    GetCursorPos(&position);
    ScreenToClient(s_window, &position);
    x = std::clamp<i32>(position.x, 0, kWidth - 1);
    y = std::clamp<i32>(position.y, 0, kHeight - 1);
}

bool window::keyDown(i32 virtualKey)
{
    return isKeyDown(virtualKey);
}

std::uint32_t host::ticks()
{
    return milliseconds();
}

}
