// The window, its 16-bit screen and its input through SDL3, with the
// replay, recording and screenshot hooks.
#include "../Window.h"
#include "Platform/Window.h"

#include "../Host.h"
#include "../InputReplay.h"
#include "../Session.h"
#include "../Trace.h"
#include "../Writer.h"

#include <SDL3/SDL.h>
#include <zlib.h>

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <deque>
#include <memory>
#include <vector>

namespace platform::window {
namespace {

// The rest of what the messages carry (Platform/Window.h): the buttons and
// keys held during a pointer message, and two keys with a light.
enum : unsigned {
    MK_LBUTTON = 0x0001,
    MK_RBUTTON = 0x0002,
    MK_SHIFT = 0x0004,
    MK_CONTROL = 0x0008,
};

// A key as Windows reports it: the virtual key, and the PC (set 1) scan
// code with its extended flag, which the game reads from lParam.
struct Key {
    SDL_Scancode scancode;
    unsigned char virtualKey;
    unsigned char scan;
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
const unsigned char kLetterScan[26] = {
    0x1E, 0x30, 0x2E, 0x20, 0x12, 0x21, 0x22, 0x23, 0x17, 0x24, 0x25, 0x26, 0x32,
    0x31, 0x18, 0x19, 0x10, 0x13, 0x1F, 0x14, 0x16, 0x2F, 0x11, 0x2D, 0x15, 0x2C,
};

bool lookUp(SDL_Scancode scancode, Key& key)
{
    if (scancode >= SDL_SCANCODE_A && scancode <= SDL_SCANCODE_Z) {
        int letter = scancode - SDL_SCANCODE_A;
        key = { scancode, static_cast<unsigned char>('A' + letter), kLetterScan[letter], false };
        return true;
    }
    if (scancode >= SDL_SCANCODE_1 && scancode <= SDL_SCANCODE_0) {
        int digit = scancode - SDL_SCANCODE_1;
        unsigned char virtualKey = digit == 9 ? '0' : static_cast<unsigned char>('1' + digit);
        key = { scancode, virtualKey, static_cast<unsigned char>(0x02 + digit), false };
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
    for (int i = 0; kSigns[i]; ++i) {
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
std::vector<std::uint16_t> g_screen(kWidth * kHeight);
bool g_dirty = true;
std::uint64_t g_changedAt = 0;
bool g_minimized = false;
bool g_sdlVideo = false;

std::deque<Message> g_messages;
bool g_down[256];
int g_mouseX = kWidth / 2;
int g_mouseY = kHeight / 2;
bool g_leftDown = false;
bool g_rightDown = false;

// Windows' double-click rule: a second press of the same button within
// the double-click time and a 4x4 pixel square of the first.
const std::uint32_t kDoubleClickTime = 500;
struct LastPress {
    bool valid = false;
    bool right = false;
    std::uint32_t time = 0;
    int x = 0;
    int y = 0;
} g_lastPress;

bool g_replaying = false;
std::vector<ReplayAction> g_replay;
std::size_t g_nextAction = 0;
std::uint32_t g_replayStart = 0;
std::string g_shotPrefix;

// A recording: the host's input waits in g_pending and reaches the game
// at the first message pump of the next millisecond of the game's clock,
// where a replay of the recording gives it the same input. The file is
// compressed when its name ends in .gz.
bool g_recording = false;
std::vector<ReplayAction> g_pending;
bool g_pumped = false;
std::uint32_t g_lastPump = 0;
std::FILE* g_recordFile = nullptr;
gzFile g_recordGz = nullptr;
std::unique_ptr<Writer> g_recorder;
std::uint32_t g_lastFlush = 0;
const std::uint32_t kLeastAdvance = 4;
const std::uint32_t kRecordShotInterval = 5000;
std::uint32_t g_nextShot = kRecordShotInterval;

// The writer's thread compresses and writes the lines.
void writeRecording(const std::string& text)
{
    if (g_recordGz) {
        gzwrite(g_recordGz, const_cast<char*>(text.data()), static_cast<unsigned>(text.size()));
        gzflush(g_recordGz, Z_SYNC_FLUSH);
    } else if (g_recordFile) {
        std::fwrite(text.data(), 1, text.size(), g_recordFile);
        std::fflush(g_recordFile);
    }
}

void recordLine(const std::string& line)
{
    if (g_recorder)
        g_recorder->add(line + "\n");
}

// Leaves nothing unwritten, for the end of the program or a crash.
void finishRecording()
{
    if (g_recorder)
        g_recorder->finish();
}

unsigned buttonFlags()
{
    unsigned flags = 0;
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

long pointParameter(int x, int y)
{
    return static_cast<long>((static_cast<unsigned>(y & 0xffff) << 16) | (x & 0xffff));
}

void queue(unsigned id, unsigned wParam, long lParam)
{
    g_messages.push_back({ id, wParam, lParam });
}

void mouseMove(int x, int y)
{
    g_mouseX = x;
    g_mouseY = y;
    queue(messagePointerMove, buttonFlags(), pointParameter(x, y));
}

void mouseButton(bool right, bool down, int x, int y)
{
    g_mouseX = x;
    g_mouseY = y;
    (right ? g_rightDown : g_leftDown) = down;
    if (!down) {
        queue(right ? messageRightUp : messageLeftUp, buttonFlags(), pointParameter(x, y));
        return;
    }
    std::uint32_t now = host::ticks();
    bool doubled = g_lastPress.valid && g_lastPress.right == right
        && now - g_lastPress.time <= kDoubleClickTime
        && std::abs(x - g_lastPress.x) <= 2 && std::abs(y - g_lastPress.y) <= 2;
    g_lastPress = { !doubled, right, now, x, y };
    unsigned id = right ? (doubled ? messageRightDoubleClick : messageRightDown)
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
    unsigned long parameter = 1u | (static_cast<unsigned long>(key.scan) << 16);
    if (key.extended)
        parameter |= 1ul << 24;
    if (down && wasDown)
        parameter |= 1ul << 30;
    if (!down)
        parameter |= (1ul << 30) | (1ul << 31);
    // The character rides above the virtual key (Platform/Keyboard.h).
    queue(down ? messageKeyDown : messageKeyUp, key.virtualKey | (typed << 8), static_cast<long>(parameter));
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
        std::_Exit(host::reported() ? host::kReportedStatus : action.status);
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
void runReplay(std::uint32_t now)
{
    while (g_nextAction < g_replay.size() && g_replay[g_nextAction].time <= now) {
        const ReplayAction& action = g_replay[g_nextAction++];
        if (!g_recording)
            apply(action);
        else if (action.kind != ReplayAction::Kind::Date)
            g_pending.push_back(action);
    }
}

// The pending input goes to the game at the first pump of a millisecond:
// a replay gives an action its time at the first pump at or after it,
// and that is the same pump. pollMessage reads the clock once per pump
// either way, so that both runs poll it the same.
void runRecording(std::uint32_t now)
{
    if (g_pumped && now == g_lastPump)
        return;
    g_pumped = true;
    g_lastPump = now;
    bool flush = false;
    // With HOMM3_SCREENSHOT set, a recording also takes a screenshot every
    // few seconds, and its replay takes the same ones.
    if (!g_shotPrefix.empty() && !g_replaying && now >= g_nextShot) {
        char name[32];
        std::snprintf(name, sizeof(name), "rec-%08u", now);
        ReplayAction shot;
        shot.kind = ReplayAction::Kind::Shot;
        shot.name = name;
        g_pending.insert(g_pending.begin(), shot);
        g_nextShot = now + kRecordShotInterval;
    }
    // The time the game spent computing since the last step.
    if (std::uint32_t lag = host::clockLag(); lag >= kLeastAdvance) {
        ReplayAction advance;
        advance.kind = ReplayAction::Kind::Advance;
        advance.seconds = lag;
        g_pending.insert(g_pending.begin(), advance);
    }
    for (ReplayAction& action : g_pending) {
        action.time = now;
        recordLine(formatAction(action));
        apply(action);
        flush = flush || (action.kind != ReplayAction::Kind::Move
                          && action.kind != ReplayAction::Kind::Advance);
    }
    g_pending.clear();
    if (flush || now - g_lastFlush >= 1000) {
        // A replay that is recorded repeats its memory too, so it waits.
        if (g_replaying)
            g_recorder->finish();
        else
            g_recorder->flush();
        g_lastFlush = now;
    }
}

// The host's input: to the game at once, or through a recording.
void hostInput(const ReplayAction& action)
{
    if (g_replaying)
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
    if (action.kind == ReplayAction::Kind::Move && !g_pending.empty()
        && g_pending.back().kind == ReplayAction::Kind::Move) {
        g_pending.back() = action;
        return;
    }
    g_pending.push_back(action);
}

ReplayAction hostAction(ReplayAction::Kind kind, int x = 0, int y = 0)
{
    ReplayAction action;
    action.kind = kind;
    action.x = std::clamp(x, 0, kWidth - 1);
    action.y = std::clamp(y, 0, kHeight - 1);
    return action;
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
    if (!g_replaying) {
        std::uint64_t now = SDL_GetTicksNS();
        if (now - last < kEventInterval)
            return;
        last = now;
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
            closing = false;
            break;
        // The screen keeps its pixels, so an exposed window is presented
        // again instead of being repainted by the game.
        case SDL_EVENT_WINDOW_EXPOSED:
            g_dirty = true;
            break;
        case SDL_EVENT_WINDOW_MINIMIZED:
            host::log("the window is minimized");
            hostInput(hostAction(ReplayAction::Kind::Minimize));
            break;
        case SDL_EVENT_WINDOW_RESTORED:
        case SDL_EVENT_WINDOW_MAXIMIZED:
            g_dirty = true;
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
            int x = static_cast<int>(SDL_floorf(fx));
            int y = static_cast<int>(SDL_floorf(fy));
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
    int got;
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
        if (!parseReplay(text, g_replay, error)) {
            host::log("HOMM3_INPUT_REPLAY %s: %s", replayPath.c_str(), error.c_str());
            return false;
        }
        for (const ReplayAction& action : g_replay) {
            if (action.kind == ReplayAction::Kind::Date)
                host::setVirtualDate(action.seconds);
        }
        g_replaying = true;
        g_replayStart = host::ticks();
    }
    if (!recordPath.empty()) {
        bool compressed = recordPath.size() > 3
            && recordPath.compare(recordPath.size() - 3, 3, ".gz") == 0;
        if (compressed)
            g_recordGz = gzopen(recordPath.c_str(), "wb6");
        else
            g_recordFile = std::fopen(recordPath.c_str(), "w");
        if (!g_recordGz && !g_recordFile) {
            host::log("HOMM3_INPUT_RECORD: cannot write %s", recordPath.c_str());
            return false;
        }
        g_recorder = std::make_unique<Writer>(writeRecording);
        recordLine("# Heroes III input, recorded from the game's start (docs/porting.md)");
        ReplayAction date;
        date.kind = ReplayAction::Kind::Date;
        date.seconds = host::virtualDate();
        recordLine(formatAction(date));
        g_recorder->flush();
        session::setRecordingFlush(finishRecording);
        g_recording = true;
        if (!g_replaying)
            g_replayStart = host::ticks();
    }
#ifdef __EMSCRIPTEN__
    // SDL would give the browser a turn at every presented frame and every
    // delay, each a timer of at least a millisecond; the host gives it its
    // turns (Host.cpp).
    SDL_SetHint(SDL_HINT_EMSCRIPTEN_ASYNCIFY, "0");
#endif
    if (!SDL_Init(SDL_INIT_VIDEO | SDL_INIT_EVENTS)) {
        host::log("SDL_Init: %s", SDL_GetError());
        return false;
    }
    g_sdlVideo = true;
    return true;
}

void shutdown()
{
    session::setRecordingFlush(nullptr);
    g_recorder.reset();
    if (g_recordGz)
        gzclose(g_recordGz);
    if (g_recordFile)
        std::fclose(g_recordFile);
    g_recordGz = nullptr;
    g_recordFile = nullptr;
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

std::uint16_t* screen()
{
    return g_screen.data();
}

int screenPitch()
{
    return kWidth * 2;
}

bool open(const char* title, bool fullscreen)
{
    if (g_window)
        return true;
    SDL_WindowFlags flags = SDL_WINDOW_RESIZABLE;
#ifdef __EMSCRIPTEN__
    // In the browser the page sizes the canvas (web/shell.html); SDL makes
    // it that many device pixels, and only the player can make it full
    // screen.
    flags |= SDL_WINDOW_HIGH_PIXEL_DENSITY;
    fullscreen = false;
#endif
    if (fullscreen && !g_replaying)
        flags |= SDL_WINDOW_FULLSCREEN;
    if (!SDL_CreateWindowAndRenderer(title, kWidth, kHeight, flags, &g_window, &g_renderer)) {
        host::report("window", "SDL_CreateWindowAndRenderer: %s", SDL_GetError());
        return false;
    }
    SDL_SetRenderLogicalPresentation(g_renderer, kWidth, kHeight,
                                     SDL_LOGICAL_PRESENTATION_LETTERBOX);
    host::log("window %s, renderer %s", fullscreen && !g_replaying ? "full screen" : "800x600",
              SDL_GetRendererName(g_renderer));
    // A full-screen game keeps the pointer on its screen, as DirectDraw's
    // exclusive mode did; SDL lets it go while the window has no focus.
    SDL_SetWindowMouseGrab(g_window, fullscreen && !g_replaying);
    g_texture = SDL_CreateTexture(g_renderer, SDL_PIXELFORMAT_RGB565,
                                  SDL_TEXTUREACCESS_STREAMING, kWidth, kHeight);
    if (!g_texture) {
        host::report("window", "SDL_CreateTexture: %s", SDL_GetError());
        return false;
    }
#ifdef __EMSCRIPTEN__
    // A page scales the screen by any factor; this keeps the pixels sharp
    // and of equal size, blending only the edges between them.
    SDL_SetTextureScaleMode(g_texture, SDL_SCALEMODE_PIXELART);
#else
    SDL_SetTextureScaleMode(g_texture, SDL_SCALEMODE_NEAREST);
#endif
    g_dirty = true;
    return true;
}

void setFullscreen(bool fullscreen)
{
#ifdef __EMSCRIPTEN__
    // A page may go full screen only in answer to the player's gesture.
    (void)fullscreen;
#else
    if (g_window && !g_replaying) {
        if (!SDL_SetWindowFullscreen(g_window, fullscreen))
            host::report("full screen", "%s: %s", fullscreen ? "on" : "off", SDL_GetError());
        SDL_SetWindowMouseGrab(g_window, fullscreen);
    }
#endif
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

void markDirty()
{
    g_dirty = true;
    g_changedAt = SDL_GetTicksNS();
}

// With a person at the controls the screen goes to the window at most
// once per kPresentInterval of the host's time; a change since waits for
// the next idle pump after it, so that a game redrawing at every pump
// does not redraw the window as often. A replay presents at every pump
// with a change (see hostEvents).
const std::uint64_t kPresentInterval = 4000000;  // nanoseconds
std::uint64_t g_lastPresent = 0;

void present()
{
    if (!g_dirty || !g_texture || host::currentTask() != host::kMainTask)
        return;
    if (!g_replaying) {
        std::uint64_t now = SDL_GetTicksNS();
        if (now - g_lastPresent < kPresentInterval)
            return;
        g_lastPresent = now;
    }
    g_dirty = false;
    std::int64_t before = trace::now();
    if (!SDL_UpdateTexture(g_texture, nullptr, g_screen.data(), screenPitch())
        || !SDL_RenderClear(g_renderer)
        || !SDL_RenderTexture(g_renderer, g_texture, nullptr, nullptr)
        || !SDL_RenderPresent(g_renderer))
        host::report("screen", "cannot be shown: %s", SDL_GetError());
    trace::event("shown %d", static_cast<int>(trace::now() - before));
}

const std::uint64_t kStanding = 4000000;  // nanoseconds

void presentStanding()
{
    if (g_dirty && !g_replaying && SDL_GetTicksNS() - g_changedAt >= kStanding)
        present();
}

namespace {

void traceMessage(const Message& message)
{
    if (!trace::on())
        return;
    int x = static_cast<short>(message.lParam & 0xffff);
    int y = static_cast<short>((message.lParam >> 16) & 0xffff);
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

bool pollMessage(Message& message)
{
    if (g_messages.empty()) {
        hostEvents();
        if (g_replaying || g_recording) {
            std::uint32_t now = host::ticks() - g_replayStart;
            if (g_replaying)
                runReplay(now);
            if (g_recording)
                runRecording(now);
        }
    }
    if (g_messages.empty())
        return false;
    message = g_messages.front();
    g_messages.pop_front();
    traceMessage(message);
    return true;
}

void cursorPosition(int& x, int& y)
{
    x = g_mouseX;
    y = g_mouseY;
}

bool keyDown(int virtualKey)
{
    return virtualKey >= 0 && virtualKey < 256 && g_down[virtualKey];
}

bool saveScreen(const std::string& path)
{
    std::FILE* file = std::fopen(path.c_str(), "wb");
    if (!file)
        return false;
    const int rowBytes = kWidth * 3;
    const std::uint32_t imageBytes = rowBytes * kHeight;
    unsigned char header[54] = { 'B', 'M' };
    auto put32 = [&](int at, std::uint32_t value) {
        for (int i = 0; i < 4; ++i)
            header[at + i] = static_cast<unsigned char>(value >> (8 * i));
    };
    put32(2, 54 + imageBytes);
    put32(10, 54);
    put32(14, 40);
    put32(18, kWidth);
    put32(22, kHeight);
    header[26] = 1;
    header[28] = 24;
    put32(34, imageBytes);
    std::fwrite(header, 1, sizeof(header), file);
    std::vector<unsigned char> row(rowBytes);
    for (int y = kHeight - 1; y >= 0; --y) {
        const std::uint16_t* pixels = &g_screen[y * kWidth];
        for (int x = 0; x < kWidth; ++x) {
            std::uint16_t pixel = pixels[x];
            int r = (pixel >> 11) & 0x1f;
            int g = (pixel >> 5) & 0x3f;
            int b = pixel & 0x1f;
            row[x * 3 + 0] = static_cast<unsigned char>((b << 3) | (b >> 2));
            row[x * 3 + 1] = static_cast<unsigned char>((g << 2) | (g >> 4));
            row[x * 3 + 2] = static_cast<unsigned char>((r << 3) | (r >> 2));
        }
        std::fwrite(row.data(), 1, row.size(), file);
    }
    return std::fclose(file) == 0;
}

}
