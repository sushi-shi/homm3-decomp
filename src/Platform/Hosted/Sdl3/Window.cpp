// The window, its 16-bit screen and its input through SDL3, with the
// replay, recording and screenshot hooks.
#include "../Window.h"
#include "Platform/Gestures.h"
#include "Platform/Pointer.h"
#include "Platform/Window.h"

#include "../Audio.h"
#include "../Host.h"
#include "../InputReplay.h"
#include "../Session.h"
#include "../System.h"
#include "../Trace.h"
#include "../Writer.h"

#include <SDL3/SDL.h>
#include <zlib.h>

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <deque>
#include <cstring>
#include <memory>
#include <optional>
#include <type_traits>
#include <utility>
#include <vector>

namespace platform::window {
namespace {

// The rest of what the messages carry (Platform/Window.h): the buttons and
// keys held during a pointer message, and two keys with a light.
enum : u32 {
    MK_LBUTTON = 0x0001,
    MK_RBUTTON = 0x0002,
    MK_SHIFT = 0x0004,
    MK_CONTROL = 0x0008,
};

// A key as Windows reports it: the virtual key, and the PC (set 1) scan
// code with its extended flag, which the game reads from lParam.
struct Key {
    SDL_Scancode scancode;
    u8 virtualKey;
    u8 scan;
    bool extended;
};

// The keys of a US keyboard. Letters and digits follow below the table.
const Key kKeys[] = {
    { SDL_SCANCODE_ESCAPE, 0x1B, 0x01, false },
    { SDL_SCANCODE_MINUS, 0xBD, 0x0C, false },
    { SDL_SCANCODE_EQUALS, 0xBB, 0x0D, false },
    { SDL_SCANCODE_BACKSPACE, 0x08, 0x0E, false },
    { SDL_SCANCODE_TAB, 0x09, 0x0F, false },
    { SDL_SCANCODE_LEFTBRACKET, 0xDB, 0x1A, false },
    { SDL_SCANCODE_RIGHTBRACKET, 0xDD, 0x1B, false },
    { SDL_SCANCODE_RETURN, 0x0D, 0x1C, false },
    { SDL_SCANCODE_LCTRL, keyControl, 0x1D, false },
    { SDL_SCANCODE_SEMICOLON, 0xBA, 0x27, false },
    { SDL_SCANCODE_APOSTROPHE, 0xDE, 0x28, false },
    { SDL_SCANCODE_GRAVE, 0xC0, 0x29, false },
    { SDL_SCANCODE_LSHIFT, keyShift, 0x2A, false },
    { SDL_SCANCODE_BACKSLASH, 0xDC, 0x2B, false },
    { SDL_SCANCODE_COMMA, 0xBC, 0x33, false },
    { SDL_SCANCODE_PERIOD, 0xBE, 0x34, false },
    { SDL_SCANCODE_SLASH, 0xBF, 0x35, false },
    { SDL_SCANCODE_RSHIFT, keyShift, 0x36, false },
    { SDL_SCANCODE_KP_MULTIPLY, 0x6A, 0x37, false },
    { SDL_SCANCODE_LALT, keyAlt, 0x38, false },
    { SDL_SCANCODE_SPACE, 0x20, 0x39, false },
    { SDL_SCANCODE_CAPSLOCK, 0x14, 0x3A, false },
    { SDL_SCANCODE_F1, 0x70, 0x3B, false },
    { SDL_SCANCODE_F2, 0x71, 0x3C, false },
    { SDL_SCANCODE_F3, 0x72, 0x3D, false },
    { SDL_SCANCODE_F4, 0x73, 0x3E, false },
    { SDL_SCANCODE_F5, 0x74, 0x3F, false },
    { SDL_SCANCODE_F6, 0x75, 0x40, false },
    { SDL_SCANCODE_F7, 0x76, 0x41, false },
    { SDL_SCANCODE_F8, 0x77, 0x42, false },
    { SDL_SCANCODE_F9, 0x78, 0x43, false },
    { SDL_SCANCODE_F10, 0x79, 0x44, false },
    { SDL_SCANCODE_NUMLOCKCLEAR, 0x90, 0x45, false },
    { SDL_SCANCODE_SCROLLLOCK, 0x91, 0x46, false },
    { SDL_SCANCODE_KP_7, 0x67, 0x47, false },
    { SDL_SCANCODE_KP_8, 0x68, 0x48, false },
    { SDL_SCANCODE_KP_9, 0x69, 0x49, false },
    { SDL_SCANCODE_KP_MINUS, 0x6D, 0x4A, false },
    { SDL_SCANCODE_KP_4, 0x64, 0x4B, false },
    { SDL_SCANCODE_KP_5, 0x65, 0x4C, false },
    { SDL_SCANCODE_KP_6, 0x66, 0x4D, false },
    { SDL_SCANCODE_KP_PLUS, 0x6B, 0x4E, false },
    { SDL_SCANCODE_KP_1, 0x61, 0x4F, false },
    { SDL_SCANCODE_KP_2, 0x62, 0x50, false },
    { SDL_SCANCODE_KP_3, 0x63, 0x51, false },
    { SDL_SCANCODE_KP_0, 0x60, 0x52, false },
    { SDL_SCANCODE_KP_PERIOD, 0x6E, 0x53, false },
    { SDL_SCANCODE_NONUSBACKSLASH, 0xE2, 0x56, false },
    { SDL_SCANCODE_F11, 0x7A, 0x57, false },
    { SDL_SCANCODE_F12, 0x7B, 0x58, false },
    { SDL_SCANCODE_KP_ENTER, 0x0D, 0x1C, true },
    { SDL_SCANCODE_RCTRL, keyControl, 0x1D, true },
    { SDL_SCANCODE_KP_DIVIDE, 0x6F, 0x35, true },
    { SDL_SCANCODE_RALT, keyAlt, 0x38, true },
    { SDL_SCANCODE_HOME, 0x24, 0x47, true },
    { SDL_SCANCODE_UP, 0x26, 0x48, true },
    { SDL_SCANCODE_PAGEUP, 0x21, 0x49, true },
    { SDL_SCANCODE_LEFT, 0x25, 0x4B, true },
    { SDL_SCANCODE_RIGHT, 0x27, 0x4D, true },
    { SDL_SCANCODE_END, 0x23, 0x4F, true },
    { SDL_SCANCODE_DOWN, 0x28, 0x50, true },
    { SDL_SCANCODE_PAGEDOWN, 0x22, 0x51, true },
    { SDL_SCANCODE_INSERT, 0x2D, 0x52, true },
    { SDL_SCANCODE_DELETE, 0x2E, 0x53, true },
};

// Set 1 scan codes of the letter and digit rows.
const u8 kLetterScan[26] = {
    0x1E, 0x30, 0x2E, 0x20, 0x12, 0x21, 0x22, 0x23, 0x17, 0x24, 0x25, 0x26, 0x32,
    0x31, 0x18, 0x19, 0x10, 0x13, 0x1F, 0x14, 0x16, 0x2F, 0x11, 0x2D, 0x15, 0x2C,
};

bool lookUp(SDL_Scancode scancode, Key& key)
{
    if (scancode >= SDL_SCANCODE_A && scancode <= SDL_SCANCODE_Z) {
        i32 letter = scancode - SDL_SCANCODE_A;
        key = { scancode, static_cast<u8>('A' + letter), kLetterScan[letter], false };
        return true;
    }
    if (scancode >= SDL_SCANCODE_1 && scancode <= SDL_SCANCODE_0) {
        i32 digit = scancode - SDL_SCANCODE_1;
        u8 virtualKey = digit == 9 ? '0' : static_cast<u8>('1' + digit);
        key = { scancode, virtualKey, static_cast<u8>(0x02 + digit), false };
        return true;
    }
    for (const Key& candidate : kKeys) {
        if (candidate.scancode == scancode) {
            key = candidate;
            return true;
        }
    }
    return false;
}

// The key of a US keyboard, by which the game knows its keys, that stands
// for the pressed one. The player's own settings decide:
//
//   a key that types nothing   what it does (Escape and Caps Lock swapped)
//   a letter, digit or sign    the US key of its unshifted character, in a
//                              layout without Latin letters the key's place
//   any other sign             the key's place on the keyboard
//
// So a shortcut is the letter printed on the key in every Latin layout.
SDL_Scancode gameKey(const SDL_KeyboardEvent& event)
{
    if (event.key & SDLK_SCANCODE_MASK)
        return static_cast<SDL_Scancode>(event.key & ~SDLK_SCANCODE_MASK);
    if (event.key == SDLK_LEFT_TAB)
        return SDL_SCANCODE_TAB;
    if (event.key == SDLK_UNKNOWN || event.key > 0x7f)
        return event.scancode;
    // The US layout itself, whatever the host's is.
    static const char kSigns[] = "-=[]\\;'`,./";
    static const SDL_Scancode kSignKeys[] = {
        SDL_SCANCODE_MINUS, SDL_SCANCODE_EQUALS, SDL_SCANCODE_LEFTBRACKET,
        SDL_SCANCODE_RIGHTBRACKET, SDL_SCANCODE_BACKSLASH, SDL_SCANCODE_SEMICOLON,
        SDL_SCANCODE_APOSTROPHE, SDL_SCANCODE_GRAVE, SDL_SCANCODE_COMMA, SDL_SCANCODE_PERIOD,
        SDL_SCANCODE_SLASH,
    };
    char character = static_cast<char>(event.key);
    if (character >= 'a' && character <= 'z')
        return static_cast<SDL_Scancode>(SDL_SCANCODE_A + (character - 'a'));
    if (character >= '1' && character <= '9')
        return static_cast<SDL_Scancode>(SDL_SCANCODE_1 + (character - '1'));
    switch (character) {
    case '0': return SDL_SCANCODE_0;
    case ' ': return SDL_SCANCODE_SPACE;
    case SDLK_ESCAPE: return SDL_SCANCODE_ESCAPE;
    case SDLK_TAB: return SDL_SCANCODE_TAB;
    case SDLK_BACKSPACE: return SDL_SCANCODE_BACKSPACE;
    case SDLK_RETURN: return SDL_SCANCODE_RETURN;
    case SDLK_DELETE: return SDL_SCANCODE_DELETE;
    }
    for (i32 i = 0; kSigns[i]; ++i) {
        if (kSigns[i] == character)
            return kSignKeys[i];
    }
    return event.scancode;
}

// What a held physical key was when it went down: its release is the same
// key even if the layout was switched in between.
SDL_Scancode g_held[SDL_SCANCODE_COUNT];

SDL_Scancode heldKey(const SDL_KeyboardEvent& event)
{
    if (event.scancode >= SDL_SCANCODE_COUNT)
        return event.scancode;
    SDL_Scancode& held = g_held[event.scancode];
    if (event.down) {
        if (!event.repeat || held == SDL_SCANCODE_UNKNOWN)
            held = gameKey(event);
        return held;
    }
    SDL_Scancode released = held != SDL_SCANCODE_UNKNOWN ? held : gameKey(event);
    held = SDL_SCANCODE_UNKNOWN;
    return released;
}

// The character the key types with the modifiers that are down, AltGr
// among them; 0 for a key that types none. The keypad stays the game's.
std::uint32_t typedBy(const SDL_KeyboardEvent& event)
{
    if (event.key & SDLK_SCANCODE_MASK)
        return 0;
    SDL_Keycode character = (event.mod & SDL_KMOD_CTRL) && !(event.mod & SDL_KMOD_MODE)
        ? event.key : SDL_GetKeyFromScancode(event.scancode, event.mod, false);
    if (character & (SDLK_SCANCODE_MASK | SDLK_EXTENDED_MASK))
        return 0;
    return character < 0x20 || character == 0x7f ? 0 : character;
}

SDL_Window* g_window = nullptr;
SDL_Renderer* g_renderer = nullptr;
SDL_Texture* g_texture = nullptr;
i32 g_margin = 0;
i32 g_wantedMargin = 0;
std::vector<std::uint16_t> g_screen(kGameWidth * kHeight);
bool g_dirty = true;
std::uint64_t g_changedAt = 0;
// Drawn since the last picture; what was drawn twice counts twice.
std::uint64_t g_changedPixels = 0;
// The window lost its picture or changed its size, so that the same picture
// has to be shown again.
bool g_exposed = true;
bool g_minimized = false;
bool g_sdlVideo = false;

std::deque<Message> g_messages;
bool g_down[256];
// The pointer in client coordinates, like the messages and the replays.
i32 g_mouseX = kGameWidth / 2;
i32 g_mouseY = kHeight / 2;
bool g_leftDown = false;
bool g_rightDown = false;

// Windows' double-click rule: a second press of the same button within
// the double-click time and a 4x4 pixel square of the first.
const std::uint32_t kDoubleClickTime = 500;
struct Press {
    bool right;
    std::uint32_t time;
    i32 x;
    i32 y;
};
// The press that the next one can double.
std::optional<Press> g_lastPress;

struct Replay {
    std::vector<ReplayAction> actions;
    std::size_t next = 0;
};
std::optional<Replay> g_replay;
std::uint32_t g_replayStart = 0;
std::string g_shotPrefix;

const std::uint32_t kLeastAdvance = 4;
const std::uint32_t kRecordShotInterval = 5000;

// A recording: the host's input waits in pending and reaches the game at
// the first message pump of the next millisecond of the game's clock,
// where a replay of the recording gives it the same input. The file is
// packed when its name ends in .gz. The writer's thread writes to it,
// so it closes after the writer has gone.
struct Recording {
    std::FILE* plain = nullptr;
    gzFile packed = nullptr;
    std::vector<ReplayAction> pending;
    std::optional<std::uint32_t> lastPump;
    std::uint32_t lastFlush = 0;
    std::uint32_t nextShot = kRecordShotInterval;
    std::unique_ptr<Writer> writer;
};
std::optional<Recording> g_recording;

// The writer's thread compresses and writes the lines.
void writeRecording(const std::string& text)
{
    if (g_recording->packed) {
        gzwrite(g_recording->packed, const_cast<char*>(text.data()), static_cast<u32>(text.size()));
        gzflush(g_recording->packed, Z_SYNC_FLUSH);
    } else {
        std::fwrite(text.data(), 1, text.size(), g_recording->plain);
        std::fflush(g_recording->plain);
    }
}

void recordLine(Recording& recording, const std::string& line)
{
    recording.writer->add(line + "\n");
}

// Leaves nothing unwritten, for the end of the program or a crash.
void finishRecording()
{
    if (g_recording && g_recording->writer)
        g_recording->writer->finish();
}

u32 buttonFlags()
{
    u32 flags = 0;
    if (g_leftDown)
        flags |= MK_LBUTTON;
    if (g_rightDown)
        flags |= MK_RBUTTON;
    if (g_down[keyShift])
        flags |= MK_SHIFT;
    if (g_down[keyControl])
        flags |= MK_CONTROL;
    return flags;
}

i32 pointParameter(i32 x, i32 y)
{
    return static_cast<i32>((static_cast<u32>(y & 0xffff) << 16) | (x & 0xffff));
}

void queue(u32 id, u32 wParam, i32 lParam)
{
    g_messages.push_back({ id, wParam, lParam });
}

void mouseMove(i32 x, i32 y)
{
    g_mouseX = x;
    g_mouseY = y;
    queue(messagePointerMove, buttonFlags(), pointParameter(x, y));
}

void mouseButton(bool right, bool down, i32 x, i32 y)
{
    g_mouseX = x;
    g_mouseY = y;
    (right ? g_rightDown : g_leftDown) = down;
    if (!down) {
        queue(right ? messageRightUp : messageLeftUp, buttonFlags(), pointParameter(x, y));
        return;
    }
    std::uint32_t now = host::ticks();
    bool doubled = g_lastPress && g_lastPress->right == right
        && now - g_lastPress->time <= kDoubleClickTime
        && std::abs(x - g_lastPress->x) <= 2 && std::abs(y - g_lastPress->y) <= 2;
    g_lastPress = doubled ? std::nullopt : std::optional(Press { right, now, x, y });
    u32 id = right ? (doubled ? messageRightDoubleClick : messageRightDown)
                        : (doubled ? messageLeftDoubleClick : messageLeftDown);
    queue(id, buttonFlags(), pointParameter(x, y));
}

void keyEvent(SDL_Scancode scancode, bool down, std::uint32_t typed)
{
    Key key;
    if (!lookUp(scancode, key))
        return;
    bool wasDown = g_down[key.virtualKey];
    g_down[key.virtualKey] = down;
    // lParam: repeat count, scan code, extended flag, previous state and
    // transition state, as messageKeyDown and messageKeyUp carry them.
    u32 parameter = 1u | (static_cast<u32>(key.scan) << 16);
    if (key.extended)
        parameter |= 1u << 24;
    if (down && wasDown)
        parameter |= 1u << 30;
    if (!down)
        parameter |= (1u << 30) | (1u << 31);
    // The character rides above the virtual key (Platform/Keyboard.h).
    queue(down ? messageKeyDown : messageKeyUp, key.virtualKey | (typed << 8), static_cast<i32>(parameter));
}

// One action of a replay or of the host's input, as the game sees it.
void apply(const ReplayAction& action)
{
    switch (action.kind) {
    case ReplayAction::Kind::Move:
        mouseMove(action.x, action.y);
        break;
    case ReplayAction::Kind::LeftDown:
    case ReplayAction::Kind::LeftUp:
    case ReplayAction::Kind::RightDown:
    case ReplayAction::Kind::RightUp: {
        bool right = action.kind == ReplayAction::Kind::RightDown
            || action.kind == ReplayAction::Kind::RightUp;
        bool down = action.kind == ReplayAction::Kind::LeftDown
            || action.kind == ReplayAction::Kind::RightDown;
        if (action.x != g_mouseX || action.y != g_mouseY)
            mouseMove(action.x, action.y);
        mouseButton(right, down, action.x, action.y);
        break;
    }
    case ReplayAction::Kind::KeyDown:
    case ReplayAction::Kind::KeyUp: {
        SDL_Scancode scancode = SDL_GetScancodeFromName(action.name.c_str());
        if (scancode == SDL_SCANCODE_UNKNOWN)
            host::report("key", "replay line %d: no key is named %s", action.line,
                         action.name.c_str());
        bool down = action.kind == ReplayAction::Kind::KeyDown;
        keyEvent(scancode, down, down ? action.typed : 0);
        break;
    }
    case ReplayAction::Kind::ScrollStart:
        if (startScroll)
            startScroll(action.x, action.y);
        break;
    case ReplayAction::Kind::Scroll:
        if (scroll)
            scroll(action.x, action.y);
        break;
    case ReplayAction::Kind::ScrollEnd:
        if (endScroll)
            endScroll();
        break;
    case ReplayAction::Kind::Zoom:
        if (zoom)
            zoom(action.x, action.y, action.steps);
        break;
    case ReplayAction::Kind::Scale:
        if (scale)
            scale(action.x, action.y, action.steps);
        break;
    case ReplayAction::Kind::Gamepad:
        gamepad = action.name == "leads" ? Gamepad::Leads
            : action.name == "rests"     ? Gamepad::Rests
                                         : Gamepad::None;
        break;
    case ReplayAction::Kind::Screen:
        g_wantedMargin = marginOfWidth(action.steps);
        break;
    case ReplayAction::Kind::Lead:
        // The controls have set it already, and may have again since.
        if (g_replay)
            focusLeads = action.name == "focus";
        break;
    case ReplayAction::Kind::Shot: {
        std::string path = g_shotPrefix + action.name + ".bmp";
        if (g_shotPrefix.empty())
            host::report("screenshot", "replay line %d: shot without HOMM3_SCREENSHOT", action.line);
        else if (!saveScreen(path))
            host::report("screenshot", "cannot write %s", path.c_str());
        trace::event("shot %s", action.name.c_str());
        break;
    }
    case ReplayAction::Kind::Close:
        queue(messageClose, 0, 0);
        break;
    case ReplayAction::Kind::Exit:
        host::log("replay line %d: exit %d", action.line, action.status);
        finishRecording();
        trace::event("exit %d", action.status);
        trace::close();
        std::fflush(nullptr);
        system::endAtOnce(host::reported() ? host::kReportedStatus : action.status);
    case ReplayAction::Kind::FocusLost:
    case ReplayAction::Kind::FocusGained:
        queue(messageActivateProgram, action.kind == ReplayAction::Kind::FocusGained, 0);
        break;
    case ReplayAction::Kind::Minimize:
    case ReplayAction::Kind::Restore:
        g_minimized = action.kind == ReplayAction::Kind::Minimize;
        break;
    case ReplayAction::Kind::Advance:
        host::advanceClock(static_cast<std::uint32_t>(action.seconds));
        break;
    case ReplayAction::Kind::Date:
        break;
    }
}

// A replay that is also recorded gives its actions as the host's input
// (the recording test): they reach the game through the recording.
void runReplay(Replay& replay, std::uint32_t now)
{
    while (replay.next < replay.actions.size() && replay.actions[replay.next].time <= now) {
        ReplayAction action = replay.actions[replay.next++];
        // Where the script's right edge is now.
        if (action.fromRight) {
            action.x += margin();
            action.fromRight = false;
        }
        if (!g_recording)
            apply(action);
        else if (action.kind != ReplayAction::Kind::Date)
            g_recording->pending.push_back(action);
    }
}

// The pending input goes to the game at the first pump of a millisecond:
// a replay gives an action its time at the first pump at or after it,
// and that is the same pump. pollMessage reads the clock once per pump
// either way, so that both runs poll it the same.
void runRecording(Recording& recording, std::uint32_t now)
{
    if (recording.lastPump == now)
        return;
    recording.lastPump = now;
    bool flush = false;
    // With HOMM3_SCREENSHOT set, a recording also takes a screenshot every
    // few seconds, and its replay takes the same ones.
    if (!g_shotPrefix.empty() && !g_replay && now >= recording.nextShot) {
        char name[32];
        std::snprintf(name, sizeof(name), "rec-%08u", now);
        ReplayAction shot;
        shot.kind = ReplayAction::Kind::Shot;
        shot.name = name;
        recording.pending.insert(recording.pending.begin(), shot);
        recording.nextShot = now + kRecordShotInterval;
    }
    // The time the game spent computing since the last step.
    if (std::uint32_t lag = host::clockLag(); lag >= kLeastAdvance) {
        ReplayAction advance;
        advance.kind = ReplayAction::Kind::Advance;
        advance.seconds = lag;
        recording.pending.insert(recording.pending.begin(), advance);
    }
    for (ReplayAction& action : recording.pending) {
        action.time = now;
        recordLine(recording, formatAction(action));
        apply(action);
        flush = flush || (action.kind != ReplayAction::Kind::Move
                          && action.kind != ReplayAction::Kind::Advance);
    }
    recording.pending.clear();
    if (flush || now - recording.lastFlush >= 1000) {
        // A replay that is recorded repeats its memory too, so it waits.
        if (g_replay)
            recording.writer->finish();
        else
            recording.writer->flush();
        recording.lastFlush = now;
    }
}

// What says the margin of every window; none for one that follows it.
std::optional<i32> fixedMargin()
{
    if (const char* width = std::getenv("HOMM3_SCREEN_WIDTH"); width && *width)
        return marginOfWidth(std::atoi(width));
    if (g_replay)
        return 0;
    if (system::kWindow.shape == system::ScreenShape::Fixed)
        return 0;
    return std::nullopt;
}

// The host's input: to the game at once, or through a recording.
void hostInput(const ReplayAction& action)
{
    if (g_replay)
        return;
    // Moves between two pumps are one, as Windows makes them: a mouse that
    // reports a thousand times a second must not leave the game a queue of
    // places to draw its pointer at.
    if (!g_recording) {
        if (action.kind == ReplayAction::Kind::Move && !g_messages.empty()
            && g_messages.back().id == messagePointerMove)
            g_messages.pop_back();
        apply(action);
        return;
    }
    std::vector<ReplayAction>& pending = g_recording->pending;
    if (action.kind == ReplayAction::Kind::Move && !pending.empty()
        && pending.back().kind == ReplayAction::Kind::Move) {
        pending.back() = action;
        return;
    }
    pending.push_back(action);
}

// From a point of the screen.
ReplayAction hostAction(ReplayAction::Kind kind, i32 x = 0, i32 y = 0)
{
    ReplayAction action;
    action.kind = kind;
    action.x = std::clamp(x, 0, width() - 1) - margin();
    action.y = std::clamp(y, 0, kHeight - 1);
    return action;
}

// Where the pointer is once the game has the input that still waits.
void latestPointer(i32& x, i32& y)
{
    x = g_mouseX;
    y = g_mouseY;
    if (!g_recording)
        return;
    for (const ReplayAction& action : g_recording->pending) {
        switch (action.kind) {
        case ReplayAction::Kind::Move:
        case ReplayAction::Kind::LeftDown:
        case ReplayAction::Kind::LeftUp:
        case ReplayAction::Kind::RightDown:
        case ReplayAction::Kind::RightUp:
            x = action.x;
            y = action.y;
            break;
        default:
            break;
        }
    }
}

// The controls count from the left edge of the picture, the game from the edge
// of its own 800 pixels.
void readControls()
{
    i32 x;
    i32 y;
    latestPointer(x, y);
    system::pollControls(x + margin(), y, [](ReplayAction action) {
        // The game asks which of the two leads as it takes a key.
        static bool focusLed = false;
        if (focusLed != focusLeads) {
            focusLed = focusLeads;
            ReplayAction lead;
            lead.kind = ReplayAction::Kind::Lead;
            lead.name = focusLeads ? "focus" : "pointer";
            hostInput(lead);
        }
        if (action.kind != ReplayAction::Kind::Scroll)
            action.x -= margin();
        hostInput(action);
    });
}

// A window on its way to the full screen, or under the player's mouse, has many
// sizes. The one it rests at counts.
const std::uint64_t kSizeRests = 200000000;  // nanoseconds

void followWindow()
{
    static i32 seen = -1;
    static i32 told = -1;
    static std::uint64_t since = 0;
    i32 w;
    i32 h;
    if (g_minimized || !g_renderer || fixedMargin() || !SDL_GetRenderOutputSize(g_renderer, &w, &h)
        || w <= 0 || h <= 0)
        return;
    const i32 now = marginFor(w, h);
    if (now != seen) {
        seen = now;
        since = SDL_GetTicksNS();
    }
    if (told < 0)
        told = g_wantedMargin;
    if (seen == told || SDL_GetTicksNS() - since < kSizeRests)
        return;
    told = seen;
    ReplayAction action;
    action.kind = ReplayAction::Kind::Screen;
    action.steps = kGameWidth + 2 * seen;
    hostInput(action);
}

// With a person at the controls the host's events are read at most once
// per kEventInterval of its time: the game pumps its messages every
// millisecond while it waits, and reading the window system's queue that
// often costs more than the game. A replay does the same work at every
// pump, so that even what the game reads from uninitialized memory
// repeats.
const std::uint64_t kEventInterval = 1000000;  // nanoseconds

void hostEvents()
{
    static bool closing = false;
    static std::uint64_t last = 0;
    if (!g_replay) {
        std::uint64_t now = SDL_GetTicksNS();
        if (now - last < kEventInterval)
            return;
        last = now;
    }
    if (!g_replay) {
        readControls();
        followWindow();
    }
    SDL_Event event;
    while (g_sdlVideo && SDL_PollEvent(&event)) {
        switch (event.type) {
        // Closing the last window also sends SDL_EVENT_QUIT; Windows sends
        // one messageClose, and the game asks once whether to quit.
        case SDL_EVENT_WINDOW_CLOSE_REQUESTED:
            closing = true;
            hostInput(hostAction(ReplayAction::Kind::Close));
            break;
        case SDL_EVENT_QUIT:
            if (!closing)
                hostInput(hostAction(ReplayAction::Kind::Close));
            closing = system::kWindow.quitRequests == system::QuitRequests::Repeated;
            break;
        // The screen keeps its pixels, so an exposed window is presented
        // again instead of being repainted by the game. So is one of another
        // size: a Mac's window grows to the full screen in steps, and would
        // stretch what it last showed on the way.
        case SDL_EVENT_WINDOW_EXPOSED:
        case SDL_EVENT_WINDOW_PIXEL_SIZE_CHANGED:
            g_dirty = true;
            g_exposed = true;
            break;
        case SDL_EVENT_WINDOW_MINIMIZED:
            host::log("the window is minimized");
            hostInput(hostAction(ReplayAction::Kind::Minimize));
            break;
        case SDL_EVENT_WINDOW_RESTORED:
        case SDL_EVENT_WINDOW_MAXIMIZED:
            g_dirty = true;
            g_exposed = true;
            hostInput(hostAction(ReplayAction::Kind::Restore));
            break;
        case SDL_EVENT_WINDOW_FOCUS_GAINED:
        case SDL_EVENT_WINDOW_FOCUS_LOST:
            hostInput(hostAction(event.type == SDL_EVENT_WINDOW_FOCUS_GAINED
                                     ? ReplayAction::Kind::FocusGained
                                     : ReplayAction::Kind::FocusLost));
            break;
        case SDL_EVENT_KEY_DOWN:
        case SDL_EVENT_KEY_UP: {
            Key key;
            SDL_Scancode scancode = heldKey(event.key);
            // AltGr, the Windows key, media keys: the game has none of them.
            if (!lookUp(scancode, key))
                break;
            ReplayAction action = hostAction(event.key.down ? ReplayAction::Kind::KeyDown
                                                            : ReplayAction::Kind::KeyUp);
            action.name = SDL_GetScancodeName(scancode);
            if (event.key.down)
                action.typed = typedBy(event.key);
            hostInput(action);
            break;
        }
        case SDL_EVENT_MOUSE_MOTION:
        case SDL_EVENT_MOUSE_BUTTON_DOWN:
        case SDL_EVENT_MOUSE_BUTTON_UP: {
            // Render coordinates are the 800x600 screen's; outside the
            // letterboxed picture they hold to its edge. The pointer is at
            // the centre of its window pixel, which shows the game's pixel
            // that the nearest-neighbour scaling sampled there.
            if (event.type == SDL_EVENT_MOUSE_MOTION) {
                event.motion.x += 0.5f;
                event.motion.y += 0.5f;
            } else {
                event.button.x += 0.5f;
                event.button.y += 0.5f;
            }
            SDL_ConvertEventToRenderCoordinates(g_renderer, &event);
            float fx = event.type == SDL_EVENT_MOUSE_MOTION ? event.motion.x : event.button.x;
            float fy = event.type == SDL_EVENT_MOUSE_MOTION ? event.motion.y : event.button.y;
            i32 x = static_cast<i32>(SDL_floorf(fx));
            i32 y = static_cast<i32>(SDL_floorf(fy));
            if (event.type == SDL_EVENT_MOUSE_MOTION) {
                hostInput(hostAction(ReplayAction::Kind::Move, x, y));
            } else if (event.button.button == SDL_BUTTON_LEFT || event.button.button == SDL_BUTTON_RIGHT) {
                bool right = event.button.button == SDL_BUTTON_RIGHT;
                bool down = event.type == SDL_EVENT_MOUSE_BUTTON_DOWN;
                hostInput(hostAction(right ? (down ? ReplayAction::Kind::RightDown : ReplayAction::Kind::RightUp)
                                           : (down ? ReplayAction::Kind::LeftDown : ReplayAction::Kind::LeftUp),
                                     x, y));
            }
            break;
        }
        default:
            break;
        }
    }
}

// Reads a script, compressed or not. A recording cut short by a crash
// ends at its last whole line.
bool readFile(const std::string& path, std::string& text)
{
    gzFile file = gzopen(path.c_str(), "rb");
    if (!file)
        return false;
    char buffer[65536];
    i32 got;
    while ((got = gzread(file, buffer, sizeof(buffer))) > 0)
        text.append(buffer, static_cast<std::size_t>(got));
    gzclose(file);
    if (got < 0)
        text.erase(text.rfind('\n') == std::string::npos ? 0 : text.rfind('\n') + 1);
    return true;
}

}

bool startup(const std::string& replayPath, const std::string& recordPath,
             const std::string& screenshotPrefix)
{
    g_shotPrefix = screenshotPrefix;
    if (!replayPath.empty()) {
        std::string text;
        std::string error;
        if (!readFile(replayPath, text)) {
            host::log("HOMM3_INPUT_REPLAY: cannot read %s", replayPath.c_str());
            return false;
        }
        Replay replay;
        if (!parseReplay(text, replay.actions, error)) {
            host::log("HOMM3_INPUT_REPLAY %s: %s", replayPath.c_str(), error.c_str());
            return false;
        }
        for (const ReplayAction& action : replay.actions) {
            if (action.kind == ReplayAction::Kind::Date)
                host::setVirtualDate(action.seconds);
        }
        g_replay = std::move(replay);
        g_replayStart = host::ticks();
    }
    if (!recordPath.empty()) {
        bool compressed = recordPath.size() > 3
            && recordPath.compare(recordPath.size() - 3, 3, ".gz") == 0;
        Recording& recording = g_recording.emplace();
        if (compressed)
            recording.packed = gzopen(recordPath.c_str(), "wb6");
        else
            recording.plain = std::fopen(recordPath.c_str(), "w");
        if (!recording.packed && !recording.plain) {
            host::log("HOMM3_INPUT_RECORD: cannot write %s", recordPath.c_str());
            g_recording.reset();
            return false;
        }
        recording.writer = std::make_unique<Writer>(writeRecording);
        recordLine(recording, "# Heroes III input, recorded from the game's start (docs/porting.md)");
        ReplayAction date;
        date.kind = ReplayAction::Kind::Date;
        date.seconds = host::virtualDate();
        recordLine(recording, formatAction(date));
        recording.writer->flush();
        session::setRecordingFlush(finishRecording);
        if (!g_replay)
            g_replayStart = host::ticks();
    }
    system::setSdlHints();
    if (!SDL_Init(SDL_INIT_VIDEO | SDL_INIT_EVENTS)) {
        host::log("SDL_Init: %s", SDL_GetError());
        return false;
    }
    g_sdlVideo = true;
    // A replay has its own.
    if (!g_replay)
        system::startControls();
    return true;
}

void shutdown()
{
    if (g_recording) {
        g_recording->writer.reset();
        if (g_recording->packed)
            gzclose(g_recording->packed);
        else
            std::fclose(g_recording->plain);
        g_recording.reset();
    }
    if (g_texture)
        SDL_DestroyTexture(g_texture);
    if (g_renderer)
        SDL_DestroyRenderer(g_renderer);
    if (g_window)
        SDL_DestroyWindow(g_window);
    g_texture = nullptr;
    g_renderer = nullptr;
    g_window = nullptr;
    if (g_sdlVideo)
        SDL_Quit();
    g_sdlVideo = false;
}

i32 margin()
{
    return g_margin;
}

i32 width()
{
    return kGameWidth + 2 * g_margin;
}

// Four pixels are a whole number of words in the lines of a BMP too.
i32 marginOfWidth(i32 width)
{
    return HOMM3_WIDE_SCREEN ? std::clamp((width - kGameWidth) / 4 * 2, 0, kMostMargin) : 0;
}

i32 marginFor(i32 windowWidth, i32 windowHeight)
{
    if (windowHeight <= 0)
        return 0;
    const i32 whole = static_cast<i32>(static_cast<i64>(kHeight) * windowWidth / windowHeight);
    return marginOfWidth(whole);
}

bool marginWaits()
{
    return g_wantedMargin != g_margin;
}

namespace {

// The texture as wide as the screen, in the middle of the window.
bool showWidth()
{
    if (g_texture)
        SDL_DestroyTexture(g_texture);
    SDL_SetRenderLogicalPresentation(g_renderer, width(), kHeight,
                                     SDL_LOGICAL_PRESENTATION_LETTERBOX);
    g_texture = SDL_CreateTexture(g_renderer, SDL_PIXELFORMAT_RGB565,
                                  SDL_TEXTUREACCESS_STREAMING, width(), kHeight);
    if (!g_texture) {
        host::report("window", "SDL_CreateTexture: %s", SDL_GetError());
        return false;
    }
    SDL_SetTextureScaleMode(g_texture, system::kWindow.scaling);
    g_dirty = true;
    g_exposed = true;
    return true;
}

}

void takeMargin()
{
    if (!marginWaits())
        return;
    g_margin = g_wantedMargin;
    g_screen.assign(static_cast<std::size_t>(width()) * kHeight, 0);
    if (g_renderer)
        showWidth();
    host::log("screen %dx%d", width(), kHeight);
}

std::uint16_t* screen()
{
    return g_screen.data();
}

i32 screenPitch()
{
    return width() * 2;
}

bool open(const char* title, bool fullscreen)
{
    if (g_window)
        return true;
    const bool fills = fullscreen && !g_replay
        && system::kWindow.fullScreen == system::FullScreen::ByGame;
    const SDL_WindowFlags flags = SDL_WINDOW_RESIZABLE | system::kWindow.flags
        | (fills ? SDL_WINDOW_FULLSCREEN : 0);
    SDL_Rect bounds;
    const bool known = SDL_GetDisplayBounds(SDL_GetPrimaryDisplay(), &bounds);
    const bool wholeDisplay = system::kWindow.size == system::WindowSize::Display && known;
    if (const std::optional<i32> fixed = fixedMargin())
        g_wantedMargin = *fixed;
    else if (known && (fills || wholeDisplay))
        g_wantedMargin = marginFor(bounds.w, bounds.h);
    if (g_replay) {
        for (const ReplayAction& action : g_replay->actions) {
            if (action.kind == ReplayAction::Kind::Screen && action.time == 0)
                g_wantedMargin = marginOfWidth(action.steps);
        }
    }
    if (!SDL_CreateWindowAndRenderer(title, wholeDisplay ? bounds.w : kGameWidth + 2 * g_wantedMargin,
                                     wholeDisplay ? bounds.h : kHeight, flags, &g_window, &g_renderer)) {
        host::report("window", "SDL_CreateWindowAndRenderer: %s", SDL_GetError());
        return false;
    }
    // The game draws nothing before the display has its last shape. A Mac takes
    // its time to fill the screen, and keeps the strip beside the camera:
    //
    //     display 1728 x 1117   ->  928
    //     what the game gets    ->  956
    if (fills) {
        SDL_RenderClear(g_renderer);
        SDL_RenderPresent(g_renderer);
        SDL_SyncWindow(g_window);
        i32 w;
        i32 h;
        if (!fixedMargin() && SDL_GetRenderOutputSize(g_renderer, &w, &h))
            g_wantedMargin = marginFor(w, h);
    }
    takeMargin();
    if (g_recording && !g_replay) {
        ReplayAction action;
        action.kind = ReplayAction::Kind::Screen;
        action.steps = width();
        recordLine(*g_recording, formatAction(action));
    }
    host::log("window %s, screen %dx%d, renderer %s",
              fills ? "full screen" : "in a frame", width(), kHeight,
              SDL_GetRendererName(g_renderer));
    // A full-screen game keeps the pointer on its screen, as DirectDraw's
    // exclusive mode did; SDL lets it go while the window has no focus.
    SDL_SetWindowMouseGrab(g_window, fills);
    return showWidth();
}

void setFullscreen(bool fullscreen)
{
    if (!g_window || g_replay || system::kWindow.fullScreen != system::FullScreen::ByGame)
        return;
    if (!SDL_SetWindowFullscreen(g_window, fullscreen))
        host::report("full screen", "%s: %s", fullscreen ? "on" : "off", SDL_GetError());
    SDL_SetWindowMouseGrab(g_window, fullscreen);
}

bool minimized()
{
    return g_minimized;
}

void restore()
{
    if (g_window && !SDL_RestoreWindow(g_window))
        host::log("SDL_RestoreWindow: %s", SDL_GetError());
}

void raise()
{
    if (g_window && !SDL_RaiseWindow(g_window))
        host::log("SDL_RaiseWindow: %s", SDL_GetError());
}

void markDirty(i32 pixels)
{
    g_dirty = true;
    g_changedPixels += static_cast<std::uint64_t>(pixels);
    g_changedAt = SDL_GetTicksNS();
}

// With a person at the controls the screen goes to the window at most
// once per kPresentInterval of the host's time; a change since waits for
// the next idle pump after it, so that a game redrawing at every pump
// does not redraw the window as often. A replay presents at every pump
// with a change (see hostEvents).
const std::uint64_t kPresentInterval = 4000000;  // nanoseconds
std::uint64_t g_lastPresent = 0;

// Where showing a picture waits for the display, each one takes a frame. The
// game draws the map and, once that is shown, the text and the pointer for
// the square that came under it. So small a change waits for the next map,
// which goes at once, or is shown alone near the end of the frame:
//
//     display   |                |                |
//     before    | map ----> show | text show      | map ----> show
//     now       | map ----> show | text  map ---> show
const std::uint64_t kNextPicture = 12000000;  // nanoseconds
const std::uint64_t kSmallChange = kGameWidth * kHeight / 4;
std::uint64_t g_shownAt = 0;

// The game marks its screen as written also when it drew the same again, as
// the pointer over a map that moved. Where showing a picture waits for the
// display, a second time takes a frame from the next one.
bool alreadyShown()
{
    static std::vector<std::remove_reference_t<decltype(g_screen[0])>> shown;
    const std::size_t bytes = g_screen.size() * sizeof(g_screen[0]);
    if (!g_exposed && shown.size() == g_screen.size()
        && std::memcmp(shown.data(), g_screen.data(), bytes) == 0)
        return true;
    shown.assign(g_screen.begin(), g_screen.end());
    g_exposed = false;
    return false;
}

FocusFrame g_focusFrame;
std::uint64_t g_askedAt = 0;

// A click may start something long, such as loading a game. The game asks for
// no input then, so nobody tells where the focus is, but its pictures are
// still shown:
//
//     click --- window closes --- files are read --- next window --- input
//                    |<------------ no frame ------------------->|
//
// A window that closes takes its frame along at once. One that stays loses it
// after this time, which is longer than an ordinary click takes.
const std::uint64_t kBusy = 50000000;  // nanoseconds

void dropOldFocus()
{
    if (!g_focusFrame.shown || (!focusEnded && SDL_GetTicksNS() - g_askedAt < kBusy))
        return;
    g_focusFrame = {};
    g_dirty = true;
    g_exposed = true;
}

void followFocus()
{
    // Only the main task may ask the game's windows.
    if (host::currentTask() != host::kMainTask)
        return;
    g_askedAt = SDL_GetTicksNS();
    focusEnded = false;
    FocusFrame frame;
    if (focusLeads && focusFrame)
        frame = focusFrame();
    if (!frame.shown)
        frame = {};
    if (frame == g_focusFrame)
        return;
    g_focusFrame = frame;
    g_dirty = true;
    g_exposed = true;
}

// A line in the gold of the game's own frames, and a dark one around it. Both
// are outside of the focused thing.
void drawFocus(std::vector<std::uint16_t>& picture)
{
    const std::uint16_t kColours[] = { 0xeeaf, 0x0000 };
    const i32 left = g_focusFrame.x + margin();
    for (i32 ring = 0; ring < 2; ++ring) {
        const auto dot = [&](i32 x, i32 y) {
            picture[std::clamp(y, 0, kHeight - 1) * width() + std::clamp(x, 0, width() - 1)] = kColours[ring];
        };
        const i32 x0 = left - 1 - ring;
        const i32 y0 = g_focusFrame.y - 1 - ring;
        const i32 x1 = left + g_focusFrame.width + ring;
        const i32 y1 = g_focusFrame.y + g_focusFrame.height + ring;
        for (i32 x = x0; x <= x1; ++x) {
            dot(x, y0);
            dot(x, y1);
        }
        for (i32 y = y0; y <= y1; ++y) {
            dot(x0, y);
            dot(x1, y);
        }
    }
}

// What the player sees: the game's screen, and the focus on it.
const std::vector<std::uint16_t>& picture()
{
    if (!g_focusFrame.shown)
        return g_screen;
    static std::vector<std::uint16_t> framed;
    framed = g_screen;
    drawFocus(framed);
    return framed;
}

void present()
{
    if (!g_dirty || !g_texture || host::currentTask() != host::kMainTask)
        return;
    if (!g_replay) {
        std::uint64_t now = SDL_GetTicksNS();
        if (now - g_lastPresent < kPresentInterval)
            return;
        if (system::kWindow.showing == system::Showing::WaitsForDisplay) {
            if (g_changedPixels < kSmallChange && !g_exposed && now - g_shownAt < kNextPicture)
                return;
            if (alreadyShown()) {
                g_dirty = false;
                g_changedPixels = 0;
                return;
            }
        }
        g_lastPresent = now;
    }
    g_dirty = false;
    std::int64_t before = trace::now();
    if (!SDL_UpdateTexture(g_texture, nullptr, picture().data(), screenPitch())
        || !SDL_RenderClear(g_renderer)
        || !SDL_RenderTexture(g_renderer, g_texture, nullptr, nullptr)
        || !SDL_RenderPresent(g_renderer))
        host::report("screen", "cannot be shown: %s", SDL_GetError());
    g_shownAt = SDL_GetTicksNS();
    g_changedPixels = 0;
    trace::event("shown %d", static_cast<i32>(trace::now() - before));
}

const std::uint64_t kStanding = 4000000;  // nanoseconds
// The console draws the map for 12 ms, and its small map before. That goes with
// the map, not alone while the map is drawn.
const std::uint64_t kSmallStanding = 40000000;  // nanoseconds

bool standsLong()
{
    const bool small = system::kWindow.showing == system::Showing::WaitsForDisplay
        && g_changedPixels < kSmallChange;
    return SDL_GetTicksNS() - g_changedAt >= (small ? kSmallStanding : kStanding);
}

void presentStanding()
{
    if (!g_replay && host::currentTask() == host::kMainTask)
        dropOldFocus();
    if (g_dirty && !g_replay && standsLong())
        present();
}

namespace {

void traceMessage(const Message& message)
{
    if (!trace::on())
        return;
    i32 x = static_cast<i16>(message.lParam & 0xffff);
    i32 y = static_cast<i16>((message.lParam >> 16) & 0xffff);
    switch (message.id) {
    case messagePointerMove: trace::event("in move %d %d", x, y); break;
    case messageLeftDown:
    case messageLeftDoubleClick: trace::event("in left-down %d %d", x, y); break;
    case messageLeftUp: trace::event("in left-up %d %d", x, y); break;
    case messageRightDown:
    case messageRightDoubleClick: trace::event("in right-down %d %d", x, y); break;
    case messageRightUp: trace::event("in right-up %d %d", x, y); break;
    case messageKeyDown: trace::event("in key-down %u", message.wParam & 0xff); break;
    case messageKeyUp: trace::event("in key-up %u", message.wParam & 0xff); break;
    case messageActivateProgram: trace::event("in focus %u", message.wParam); break;
    }
}

}

void showSystemCursor(bool visible)
{
    if (!g_sdlVideo)
        return;
    if (visible)
        SDL_ShowCursor();
    else
        SDL_HideCursor();
}

namespace {

// Some windows of the game do not animate at a turn of its loop that brings a
// move. Where showing a picture waits for the display, a turn takes a whole
// frame, and a stick or a mouse that keeps moving has a move for each. So
// every other turn goes without one:
//
//     turn       1     2     3     4
//     pointer    a     b     c     d
//     message    a     -     c     -
//     animation        x           x
//
// The pointer is at its new place at once (cursorPosition). A click or a key
// waits for nothing. Recordings and replays keep every move.
bool g_moveGiven = false;  // in this turn
bool g_restsNow = false;   // as the turn before had one

bool onlyMoveWaits()
{
    return !g_replay && !g_recording && g_messages.size() == 1
        && g_messages.front().id == messagePointerMove;
}

// The game reads until there is nothing more.
bool endTurn()
{
    g_restsNow = g_moveGiven;
    g_moveGiven = false;
    return false;
}

}

bool pollMessage(Message& message)
{
    if (g_messages.empty() || onlyMoveWaits()) {
        hostEvents();
        if (g_replay || g_recording) {
            std::uint32_t now = host::ticks() - g_replayStart;
            if (g_replay)
                runReplay(*g_replay, now);
            if (g_recording)
                runRecording(*g_recording, now);
        }
    }
    followFocus();
    if (g_messages.empty() || (onlyMoveWaits() && (g_moveGiven || g_restsNow)))
        return endTurn();
    message = g_messages.front();
    g_messages.pop_front();
    g_moveGiven = g_moveGiven || message.id == messagePointerMove;
    traceMessage(message);
    return true;
}

void cursorPosition(i32& x, i32& y)
{
    x = g_mouseX + margin();
    y = g_mouseY;
}

bool keyDown(i32 virtualKey)
{
    return virtualKey >= 0 && virtualKey < 256 && g_down[virtualKey];
}

bool saveScreen(const std::string& path)
{
    std::FILE* file = std::fopen(path.c_str(), "wb");
    if (!file)
        return false;
    const i32 rowBytes = width() * 3;
    const std::uint32_t imageBytes = rowBytes * kHeight;
    u8 header[54] = { 'B', 'M' };
    auto put32 = [&](i32 at, std::uint32_t value) {
        for (i32 i = 0; i < 4; ++i)
            header[at + i] = static_cast<u8>(value >> (8 * i));
    };
    put32(2, 54 + imageBytes);
    put32(10, 54);
    put32(14, 40);
    put32(18, width());
    put32(22, kHeight);
    header[26] = 1;
    header[28] = 24;
    put32(34, imageBytes);
    std::fwrite(header, 1, sizeof(header), file);
    std::vector<u8> row(rowBytes);
    const std::vector<std::uint16_t>& shown = picture();
    for (i32 y = kHeight - 1; y >= 0; --y) {
        const std::uint16_t* pixels = &shown[y * width()];
        for (i32 x = 0; x < width(); ++x) {
            std::uint16_t pixel = pixels[x];
            i32 r = (pixel >> 11) & 0x1f;
            i32 g = (pixel >> 5) & 0x3f;
            i32 b = pixel & 0x1f;
            row[x * 3 + 0] = static_cast<u8>((b << 3) | (b >> 2));
            row[x * 3 + 1] = static_cast<u8>((g << 2) | (g >> 4));
            row[x * 3 + 2] = static_cast<u8>((r << 3) | (r >> 2));
        }
        std::fwrite(row.data(), 1, row.size(), file);
    }
    return std::fclose(file) == 0;
}

}
