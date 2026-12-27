// The window, its 16-bit screen and its input through SDL3, with the
// replay, recording and screenshot hooks.
#include "../Window.h"
#include "Platform/Input.h"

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
#include <memory>
#include <optional>
#include <utility>
#include <vector>

namespace platform::window {
namespace {

// The game's key of a key on the keyboard.
struct KeyPlace {
    SDL_Scancode scancode;
    Key key;
};

const KeyPlace kKeys[] = {
    { SDL_SCANCODE_ESCAPE, keyEscape },
    { SDL_SCANCODE_MINUS, keyMinus },
    { SDL_SCANCODE_EQUALS, keyEquals },
    { SDL_SCANCODE_BACKSPACE, keyBackspace },
    { SDL_SCANCODE_TAB, keyTab },
    { SDL_SCANCODE_LEFTBRACKET, keyLeftBracket },
    { SDL_SCANCODE_RIGHTBRACKET, keyRightBracket },
    { SDL_SCANCODE_RETURN, keyEnter },
    { SDL_SCANCODE_LCTRL, keyControl },
    { SDL_SCANCODE_SEMICOLON, keySemicolon },
    { SDL_SCANCODE_APOSTROPHE, keyApostrophe },
    { SDL_SCANCODE_GRAVE, keyGrave },
    { SDL_SCANCODE_LSHIFT, keyLeftShift },
    { SDL_SCANCODE_BACKSLASH, keyBackslash },
    { SDL_SCANCODE_COMMA, keyComma },
    { SDL_SCANCODE_PERIOD, keyPeriod },
    { SDL_SCANCODE_SLASH, keySlash },
    { SDL_SCANCODE_RSHIFT, keyRightShift },
    { SDL_SCANCODE_KP_MULTIPLY, keyKeypadMultiply },
    { SDL_SCANCODE_LALT, keyAlt },
    { SDL_SCANCODE_SPACE, keySpace },
    { SDL_SCANCODE_CAPSLOCK, keyCapsLock },
    { SDL_SCANCODE_F1, keyF1 },
    { SDL_SCANCODE_F2, keyF2 },
    { SDL_SCANCODE_F3, keyF3 },
    { SDL_SCANCODE_F4, keyF4 },
    { SDL_SCANCODE_F5, keyF5 },
    { SDL_SCANCODE_F6, keyF6 },
    { SDL_SCANCODE_F7, keyF7 },
    { SDL_SCANCODE_F8, keyF8 },
    { SDL_SCANCODE_F9, keyF9 },
    { SDL_SCANCODE_F10, keyF10 },
    { SDL_SCANCODE_NUMLOCKCLEAR, keyNumLock },
    { SDL_SCANCODE_SCROLLLOCK, keyScrollLock },
    { SDL_SCANCODE_KP_7, keyHome },
    { SDL_SCANCODE_KP_8, keyUp },
    { SDL_SCANCODE_KP_9, keyPageUp },
    { SDL_SCANCODE_KP_MINUS, keyKeypadMinus },
    { SDL_SCANCODE_KP_4, keyLeft },
    { SDL_SCANCODE_KP_5, keyKeypad5 },
    { SDL_SCANCODE_KP_6, keyRight },
    { SDL_SCANCODE_KP_PLUS, keyKeypadPlus },
    { SDL_SCANCODE_KP_1, keyEnd },
    { SDL_SCANCODE_KP_2, keyDown },
    { SDL_SCANCODE_KP_3, keyPageDown },
    { SDL_SCANCODE_KP_0, keyInsert },
    { SDL_SCANCODE_KP_PERIOD, keyDelete },
    { SDL_SCANCODE_NONUSBACKSLASH, keyExtraBackslash },
    { SDL_SCANCODE_F11, keyF11 },
    { SDL_SCANCODE_F12, keyF12 },
    { SDL_SCANCODE_KP_ENTER, keyEnter },
    { SDL_SCANCODE_RCTRL, keyControl },
    { SDL_SCANCODE_KP_DIVIDE, keySlash },
    { SDL_SCANCODE_RALT, keyAlt },
    { SDL_SCANCODE_HOME, keyHome },
    { SDL_SCANCODE_UP, keyUp },
    { SDL_SCANCODE_PAGEUP, keyPageUp },
    { SDL_SCANCODE_LEFT, keyLeft },
    { SDL_SCANCODE_RIGHT, keyRight },
    { SDL_SCANCODE_END, keyEnd },
    { SDL_SCANCODE_DOWN, keyDown },
    { SDL_SCANCODE_PAGEDOWN, keyPageDown },
    { SDL_SCANCODE_INSERT, keyInsert },
    { SDL_SCANCODE_DELETE, keyDelete },
};

// The letters from A to Z and the digits from 1 to 0, as SDL counts them.
const Key kLetterKeys[] = {
    keyA, keyB, keyC, keyD, keyE, keyF, keyG, keyH, keyI, keyJ, keyK, keyL, keyM,
    keyN, keyO, keyP, keyQ, keyR, keyS, keyT, keyU, keyV, keyW, keyX, keyY, keyZ,
};
const Key kDigitKeys[] = { key1, key2, key3, key4, key5, key6, key7, key8, key9, key0 };

// None for a key that the game does not know.
std::optional<Key> lookUp(SDL_Scancode scancode)
{
    if (scancode >= SDL_SCANCODE_A && scancode <= SDL_SCANCODE_Z)
        return kLetterKeys[scancode - SDL_SCANCODE_A];
    if (scancode >= SDL_SCANCODE_1 && scancode <= SDL_SCANCODE_0)
        return kDigitKeys[scancode - SDL_SCANCODE_1];
    for (const KeyPlace& place : kKeys) {
        if (place.scancode == scancode)
            return place.key;
    }
    return std::nullopt;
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
std::vector<std::uint16_t> g_screen(kWidth * kHeight);
bool g_dirty = true;
std::uint64_t g_changedAt = 0;
bool g_minimized = false;
bool g_sdlVideo = false;

std::deque<InputEvent> g_events;
bool g_shiftDown = false;
bool g_controlDown = false;
bool g_altDown = false;
ScreenPoint g_pointer = { kWidth / 2, kHeight / 2 };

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
// the first pump of the next millisecond of the game's clock,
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

void pointerEvent(InputKind kind, i32 x, i32 y)
{
    g_pointer = { x, y };
    InputEvent event = {};
    event.kind = kind;
    event.x = x;
    event.y = y;
    g_events.push_back(event);
}

// A button at another place than the pointer's moves it there first.
void moveTo(i32 x, i32 y)
{
    if (x != g_pointer.x || y != g_pointer.y)
        pointerEvent(inputPointerMove, x, y);
}

// A press is one more reading of the clock: recordings were made with it,
// and they repeat only with the same number of readings (../Window.cpp).
void press(InputKind kind, i32 x, i32 y)
{
    moveTo(x, y);
    host::ticks();
    pointerEvent(kind, x, y);
}

void keyEvent(SDL_Scancode scancode, bool down, u32 typed)
{
    const std::optional<Key> key = lookUp(scancode);
    if (!key)
        return;
    if (*key == keyLeftShift || *key == keyRightShift)
        g_shiftDown = down;
    else if (*key == keyControl)
        g_controlDown = down;
    else if (*key == keyAlt)
        g_altDown = down;
    InputEvent event = {};
    event.kind = down ? inputKeyDown : inputKeyUp;
    event.key = *key;
    event.typed = typed;
    g_events.push_back(event);
}

void windowEvent(InputKind kind)
{
    InputEvent event = {};
    event.kind = kind;
    g_events.push_back(event);
}

// One action of a replay or of the host's input, as the game sees it.
void apply(const ReplayAction& action)
{
    switch (action.kind) {
    case ReplayAction::Kind::Move:
        pointerEvent(inputPointerMove, action.x, action.y);
        break;
    case ReplayAction::Kind::LeftDown:
        press(inputLeftDown, action.x, action.y);
        break;
    case ReplayAction::Kind::LeftUp:
        moveTo(action.x, action.y);
        pointerEvent(inputLeftUp, action.x, action.y);
        break;
    case ReplayAction::Kind::RightDown:
        press(inputRightDown, action.x, action.y);
        break;
    case ReplayAction::Kind::RightUp:
        moveTo(action.x, action.y);
        pointerEvent(inputRightUp, action.x, action.y);
        break;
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
        windowEvent(inputClose);
        break;
    case ReplayAction::Kind::Exit:
        host::log("replay line %d: exit %d", action.line, action.status);
        finishRecording();
        trace::event("exit %d", action.status);
        trace::close();
        std::fflush(nullptr);
        std::_Exit(host::reported() ? host::kReportedStatus : action.status);
    case ReplayAction::Kind::FocusLost:
        windowEvent(inputFocusLost);
        break;
    case ReplayAction::Kind::FocusGained:
        windowEvent(inputFocusGained);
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
        const ReplayAction& action = replay.actions[replay.next++];
        if (!g_recording)
            apply(action);
        else if (action.kind != ReplayAction::Kind::Date)
            g_recording->pending.push_back(action);
    }
}

// The pending input goes to the game at the first pump of a millisecond:
// a replay gives an action its time at the first pump at or after it,
// and that is the same pump. pollInput reads the clock once per pump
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

// The host's input: to the game at once, or through a recording.
void hostInput(const ReplayAction& action)
{
    if (g_replay)
        return;
    // Moves between two pumps are one, as in the original: a mouse that
    // reports a thousand times a second must not leave the game a queue of
    // places to draw its pointer at.
    if (!g_recording) {
        if (action.kind == ReplayAction::Kind::Move && !g_events.empty()
            && g_events.back().kind == inputPointerMove)
            g_events.pop_back();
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

ReplayAction hostAction(ReplayAction::Kind kind, i32 x = 0, i32 y = 0)
{
    ReplayAction action;
    action.kind = kind;
    action.x = std::clamp(x, 0, kWidth - 1);
    action.y = std::clamp(y, 0, kHeight - 1);
    return action;
}

// With a person at the controls the host's events are read at most once
// per kEventInterval of its time: the game asks for its input every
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
    SDL_Event event;
    while (g_sdlVideo && SDL_PollEvent(&event)) {
        switch (event.type) {
        // Closing the last window also sends SDL_EVENT_QUIT; the game gets
        // one inputClose and asks once whether to quit.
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
        // again instead of being repainted by the game. So is one of another
        // size: a Mac's window grows to the full screen in steps, and would
        // stretch what it last showed on the way.
        case SDL_EVENT_WINDOW_EXPOSED:
        case SDL_EVENT_WINDOW_PIXEL_SIZE_CHANGED:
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
            SDL_Scancode scancode = heldKey(event.key);
            // AltGr, the Windows key, media keys: the game has none of them.
            if (!lookUp(scancode))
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

std::uint16_t* screen()
{
    return g_screen.data();
}

i32 screenPitch()
{
    return kWidth * 2;
}

bool open(const char* title, bool fullscreen)
{
    if (g_window)
        return true;
    const bool fills = fullscreen && !g_replay
        && system::kWindow.fullScreen == system::FullScreen::ByGame;
    const SDL_WindowFlags flags = SDL_WINDOW_RESIZABLE | system::kWindow.flags
        | (fills ? SDL_WINDOW_FULLSCREEN : 0);
    if (!SDL_CreateWindowAndRenderer(title, kWidth, kHeight, flags, &g_window, &g_renderer)) {
        host::report("window", "SDL_CreateWindowAndRenderer: %s", SDL_GetError());
        return false;
    }
    SDL_SetRenderLogicalPresentation(g_renderer, kWidth, kHeight,
                                     SDL_LOGICAL_PRESENTATION_LETTERBOX);
    host::log("window %s, renderer %s", fills ? "full screen" : "800x600",
              SDL_GetRendererName(g_renderer));
    // A full-screen game keeps the pointer on its screen; SDL lets it go while
    // the window has no focus.
    SDL_SetWindowMouseGrab(g_window, fills);
    g_texture = SDL_CreateTexture(g_renderer, SDL_PIXELFORMAT_RGB565,
                                  SDL_TEXTUREACCESS_STREAMING, kWidth, kHeight);
    if (!g_texture) {
        host::report("window", "SDL_CreateTexture: %s", SDL_GetError());
        return false;
    }
    SDL_SetTextureScaleMode(g_texture, system::kWindow.scaling);
    g_dirty = true;
    return true;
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
    if (!g_replay) {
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
    trace::event("shown %d", static_cast<i32>(trace::now() - before));
}

const std::uint64_t kStanding = 4000000;  // nanoseconds

void presentStanding()
{
    if (g_dirty && !g_replay && SDL_GetTicksNS() - g_changedAt >= kStanding)
        present();
}

namespace {

void traceInput(const InputEvent& event)
{
    if (!trace::on())
        return;
    switch (event.kind) {
    case inputPointerMove: trace::event("in move %d %d", event.x, event.y); break;
    case inputLeftDown: trace::event("in left-down %d %d", event.x, event.y); break;
    case inputLeftUp: trace::event("in left-up %d %d", event.x, event.y); break;
    case inputRightDown: trace::event("in right-down %d %d", event.x, event.y); break;
    case inputRightUp: trace::event("in right-up %d %d", event.x, event.y); break;
    case inputKeyDown: trace::event("in key-down %d", static_cast<i32>(event.key)); break;
    case inputKeyUp: trace::event("in key-up %d", static_cast<i32>(event.key)); break;
    case inputFocusGained: trace::event("in focus 1"); break;
    case inputFocusLost: trace::event("in focus 0"); break;
    case inputMenuCommand:
    case inputClose: break;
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

bool pollInput(InputEvent& event)
{
    if (g_events.empty()) {
        hostEvents();
        if (g_replay || g_recording) {
            std::uint32_t now = host::ticks() - g_replayStart;
            if (g_replay)
                runReplay(*g_replay, now);
            if (g_recording)
                runRecording(*g_recording, now);
        }
    }
    if (g_events.empty())
        return false;
    event = g_events.front();
    g_events.pop_front();
    traceInput(event);
    return true;
}

void requestClose()
{
    InputEvent event = {};
    event.kind = inputClose;
    g_events.push_front(event);
}

bool saveScreen(const std::string& path)
{
    std::FILE* file = std::fopen(path.c_str(), "wb");
    if (!file)
        return false;
    const i32 rowBytes = kWidth * 3;
    const std::uint32_t imageBytes = rowBytes * kHeight;
    u8 header[54] = { 'B', 'M' };
    auto put32 = [&](i32 at, std::uint32_t value) {
        for (i32 i = 0; i < 4; ++i)
            header[at + i] = static_cast<u8>(value >> (8 * i));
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
    std::vector<u8> row(rowBytes);
    for (i32 y = kHeight - 1; y >= 0; --y) {
        const std::uint16_t* pixels = &g_screen[y * kWidth];
        for (i32 x = 0; x < kWidth; ++x) {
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

// Input.h: the state that the events above leave.
bool platform::isModifierDown(Modifier modifier)
{
    switch (modifier) {
    case modifierShift: return window::g_shiftDown;
    case modifierControl: return window::g_controlDown;
    case modifierAlt: return window::g_altDown;
    }
    return false;
}

platform::ScreenPoint platform::pointerPosition()
{
    return window::g_pointer;
}
