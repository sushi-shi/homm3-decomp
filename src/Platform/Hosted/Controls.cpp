#include "Controls.h"

#include "Window.h"

#include "Platform/Gestures.h"
#include "Platform/Pointer.h"
#include "Platform/ScreenKeyboard.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <iterator>
#include <optional>
#include <variant>

namespace platform::controls {
namespace {

using Kind = ReplayAction::Kind;

Point clamped(Point point)
{
    return { std::clamp(point.x, 0.0f, window::width() - 1.0f),
             std::clamp(point.y, 0.0f, window::kHeight - 1.0f) };
}

ReplayAction pointerAction(Kind kind, Point at)
{
    ReplayAction action;
    action.kind = kind;
    action.x = static_cast<i32>(at.x);
    action.y = static_cast<i32>(at.y);
    return action;
}

ReplayAction keyAction(Kind kind, const char* name, std::uint32_t typed = 0)
{
    ReplayAction action;
    action.kind = kind;
    action.name = name;
    action.typed = typed;
    return action;
}

// A text field refuses a brace, which marks colours in the game's texts.
// A button that types one does nothing there, and the game's shortcuts,
// which read the key and not its character, still take it.
const std::uint32_t kNotForText = '{';

struct KeyButton {
    u32 button;
    const char* key;
    std::uint32_t typed = 0;
};

// The same on every screen that does not name another key below. A button
// without a key does nothing: the letters of the game's shortcuts mean another
// thing in every window.
const KeyButton kKeyButtons[] = {
    { buttonBack, "Escape", kBackButton },
    { buttonStart, "Return" },
    { buttonTop, nullptr },
    { buttonSide, nullptr },
    { buttonL, nullptr },
    { buttonR, nullptr },
    // Elsewhere Backspace, which repeats (kRepeatingButtons).
    { buttonStickL, nullptr },
    { buttonStickR, "Tab" },
    // Any key that the game has no use for; the character counts.
    { buttonSelect, "F12", kEditWholeText },
};

struct ScreenButton {
    Screen screen;
    KeyButton key;
};
const ScreenButton kScreenButtons[] = {
    // Escape would ask to leave the game, and a Back too many closes a window
    // and comes here. The options have that too. One that was pressed while the
    // window still closed waits for the map as Escape, which kBackButton tells.
    { Screen::Map, { buttonBack, nullptr } },
    // L and R are openByHolding's, Top is holdToEndTurn's.
    { Screen::Map, { buttonSide, "C", kNotForText } },     // the spell book
    { Screen::Map, { buttonZR, "M", kNotForText } },    // the hero goes on
    { Screen::Map, { buttonStart, "O", kNotForText } },  // options
    { Screen::Map, { buttonSelect, "V", kNotForText } }, // the world view
    // Visits the place that the hero stands on once more.
    { Screen::Map, { buttonStickL, "Space", kNotForText } },
    { Screen::Battle, { buttonSide, "C", kNotForText } },
    { Screen::Battle, { buttonL, "W", kNotForText } },  // wait
    { Screen::Battle, { buttonR, "D", kNotForText } },  // defend
    { Screen::Battle, { buttonStart, "O", kNotForText } },
    { Screen::WorldView, { buttonSelect, "Escape", kBackButton } },
    { Screen::WorldView, { buttonStart, "P", kNotForText } },  // the puzzle map
    { Screen::WorldView, { buttonSide, "U", kNotForText } },     // underground and back
    { Screen::Town, { buttonL, "H", kNotForText } },    // the previous town
    { Screen::Town, { buttonR, "T", kNotForText } },    // the next town
    { Screen::Hero, { buttonL, "PageUp", kNotForText } },    // the hero before
    { Screen::Hero, { buttonR, "PageDown", kNotForText } },  // the next hero
    { Screen::Saves, { buttonTop, "Delete", kDeleteFile } },  // the game asks first
    { Screen::Overview, { buttonL, "H", kNotForText } },  // heroes
    { Screen::Overview, { buttonR, "T", kNotForText } },  // towns
    // The button that opened a window closes it. The adventure map's options
    // do not take Return.
    { Screen::Overview, { buttonTop, "Escape", kBackButton } },
    { Screen::Spellbook, { buttonSide, "Escape", kBackButton } },
    { Screen::Options, { buttonStart, "Escape", kBackButton } },
};
// On the map: held for a while it ends the turn, so that a slip does not, and
// a short press opens the kingdom overview.
const u32 kEndTurnButton = buttonTop;
const float kEndTurnSeconds = 0.6f;

Screen screen()
{
    return screenShown ? screenShown() : Screen::Other;
}

const KeyButton* screenKey(u32 button)
{
    const Screen now = screen();
    for (const ScreenButton& at : kScreenButtons) {
        if (at.screen == now && at.key.button == button)
            return &at.key;
    }
    return nullptr;
}

// Held, these go on as the keys of a keyboard do.
const KeyButton kRepeatingButtons[] = {
    { buttonLeft, "Left" },
    { buttonUp, "Up" },
    { buttonRight, "Right" },
    { buttonDown, "Down" },
    { buttonStickL, "Backspace" },
};
const u32 kRightButtons = buttonZL;

// The devices as they are and as they were at the reading before.
struct Pad {
    Devices now;
    u32 before = 0;
    u32 down() const { return now.buttons & ~before; }
    u32 up() const { return before & ~now.buttons; }
};
Pad g_pad;
std::uint64_t g_lastTime = 0;  // nanoseconds

// --- The sticks -----------------------------------------------------------

// A worn stick does not come back to the middle, by up to about this much.
//
//     0 ------ 0.24 --------- 0.3 ------------- 1
//       rests   |  moves what  |  also takes the
//               |  it leads    |  lead from the cross
const float kDeadZone = 0.24f;
const float kTakesLead = 0.3f;
// Pixels of the game's screen a second, with the stick all the way over: at
// first, and once it was held there for a while.
const float kPointer = 600.0f;
const float kFarPointer = 1100.0f;
const float kFarSeconds = 0.5f;
// From here on a stick counts as all the way over.
const float kAllTheWay = 0.95f;

float stickWay(Stick stick)
{
    return std::min(std::hypot(stick.x, stick.y), 1.0f);
}

// While the cross leads, a stick that hardly leans does not.
bool stickIsUsed(Stick stick)
{
    return stickWay(stick) > (focusLeads ? kTakesLead : kDeadZone);
}

// How far the stick is held over, 0 to 1. It grows with the square of the
// stick's way beyond the dead zone, so that small moves stay exact.
//
//     speed |          /
//           |        _/
//           |     __/
//           +--.--------
//             dead zone 1
float stickPart(Stick stick)
{
    float beyond = std::max(stickWay(stick) - kDeadZone, 0.0f) / (1.0f - kDeadZone);
    return beyond * beyond;
}

// A short push stays exact and a long one crosses the screen in a second.
//
//     1100 |      ______
//      600 |_____/
//          +--------------
//          0     0.5 s     all the way over
float g_farSeconds = 0;

Point stickSpeed(Stick stick, float seconds)
{
    float part = stickPart(stick);
    g_farSeconds = stickWay(stick) >= kAllTheWay ? g_farSeconds + seconds : 0;
    if (part == 0)
        return { 0, 0 };
    float far = std::min(g_farSeconds / kFarSeconds, 1.0f);
    float scale = part * (kPointer + (kFarPointer - kPointer) * far * far) / stickWay(stick);
    return { stick.x * scale, stick.y * scale };
}

// The pointer between two pixels; the game keeps whole ones.
Point g_pointer = { window::kGameWidth / 2.0f, window::kHeight / 2.0f };

PointerSpot spotUnderPointer()
{
    if (!pointerSpot)
        return {};
    // The game counts from the edge of its own 800 pixels.
    return pointerSpot(static_cast<i32>(g_pointer.x) - window::margin(),
                       static_cast<i32>(g_pointer.y));
}

// The pointer brakes when it reaches something to click, so that a button
// or an enemy is not overshot. A stick that is held over moves on.
//
//     speed 1 |-----+           _______
//             |     |          /
//        0.25 |     +---------+
//             +-----+---------+----+---
//                   reached   0.15 0.4 s
//
// A mouse and a finger never brake.
//
// In a crowd, as in a town, only the first target brakes: the next one does
// once the stick was eased below half its way, or after 0.6 s.
const float kBraked = 0.25f;
const float kBrakeSeconds = 0.15f;
const float kReleaseSeconds = 0.25f;
const float kNextBrakeSeconds = 0.6f;
const float kEased = 0.5f;

class Brake {
public:
    // The part of its speed that the pointer keeps. way is the stick's, 0 to 1.
    float speed(std::uintptr_t target, float way, float seconds)
    {
        m_since += seconds;
        if (way < kEased)
            m_eased = true;
        if (target != m_target) {
            m_target = target;
            if (target && (m_eased || m_since > kNextBrakeSeconds)) {
                m_since = 0;
                m_eased = false;
                m_braked = target;
            }
        }
        if (!target || target != m_braked)
            return 1;
        float released = (m_since - kBrakeSeconds) / kReleaseSeconds;
        return kBraked + (1 - kBraked) * std::clamp(released, 0.0f, 1.0f);
    }

private:
    std::uintptr_t m_target = 0;
    std::uintptr_t m_braked = 0;  // the last one that braked
    float m_since = kNextBrakeSeconds;  // that it did
    bool m_eased = true;
};
Brake g_brake;

// On an enemy in battle the right stick chooses the side to attack from. It
// moves the map elsewhere.
//
//     stick   \       the pointer goes to the upper left of the enemy's
//              o      hex, and the creature attacks from there
//
// On its way back to the middle a stick means no side.
const float kAimWay = 0.5f;

void aimByStick(const GiveInput& give)
{
    Stick stick = g_pad.now.right;
    if (!aimAttack || stickWay(stick) < kAimWay)
        return;
    Aim aim = aimAttack(static_cast<i32>(g_pointer.x) - window::margin(), static_cast<i32>(g_pointer.y),
                        stick.x, stick.y);
    i32 x = aim.x + window::margin();
    if (!aim.taken || (x == static_cast<i32>(g_pointer.x) && aim.y == static_cast<i32>(g_pointer.y)))
        return;
    g_pointer = { static_cast<float>(x), static_cast<float>(aim.y) };
    pointerIsFinger = false;
    give(pointerAction(Kind::Move, g_pointer));
}

void moveByStick(float seconds, const GiveInput& give)
{
    const Stick stick = stickIsUsed(g_pad.now.left) ? g_pad.now.left : Stick();
    Point speed = stickSpeed(stick, seconds);
    float kept = g_brake.speed(spotUnderPointer().target, stickWay(stick), seconds);
    if (speed.x == 0 && speed.y == 0) {
        aimByStick(give);
        return;
    }
    Point next = clamped({ g_pointer.x + speed.x * kept * seconds, g_pointer.y + speed.y * kept * seconds });
    bool moved = static_cast<i32>(next.x) != static_cast<i32>(g_pointer.x)
        || static_cast<i32>(next.y) != static_cast<i32>(g_pointer.y);
    g_pointer = next;
    pointerIsFinger = false;
    if (moved)
        give(pointerAction(Kind::Move, g_pointer));
}

// --- The touch screen -------------------------------------------------------

const float kRestSeconds = 0.4f;
const float kRestPixels = 10.0f;

// What the fingers on the panel are doing.
//
//     none --down--> resting --up--------> left click
//                       |----moves-------> scrolling, where the game has
//                       |                  something to scroll, or else
//                       |                  dragging  (left button held)
//                       |----0.4 s-------> describing (right button held)
//                       |----second one--> pinching
//
// A scroll that is let go in motion runs out by itself. After a pinch no
// finger counts until all are up.
struct NoFinger {};
struct Resting {
    Point start;
    float seconds;
};
struct Dragging {};
struct Describing {};
struct Scrolling {
    Point at;
    Point speed;  // pixels a second
};
struct Pinching {
    float apart;  // at the last step
};
struct RunningOut {
    Point speed;
    Point rest = { 0, 0 };  // the part of a pixel that is not given yet
};
// It closed the software keyboard or pinched and is still down.
struct Ignored {};
std::variant<NoFinger, Resting, Dragging, Describing, Scrolling, Pinching, RunningOut, Ignored> g_finger;

// Two fingers this much further apart, or closer, are one step.
const float kPinchStep = 1.4f;
// Closer fingers are too near for a ratio.
const float kLeastApart = 30.0f;

// A finger's speed counts over about this time.
const float kSpeedSeconds = 0.05f;
// Slower ones leave the picture where it is.
const float kRunsOut = 250.0f;
const float kStops = 60.0f;
const float kFastestRun = 3000.0f;
// In this time a scroll that runs out loses two thirds of its speed.
const float kRunSeconds = 0.35f;

// The pointer has its own place, which a finger does not change. The game
// takes a click where it last saw the mouse, so that one goes to the finger
// and comes back once the game had the time to answer:
//
//     finger          down   up
//     mouse     home ---------| at it, 0.25 s |-- home
//     drawn     home --------------------------------
//
// It is with the finger as long as that holds a button. A finger that
// scrolls leaves it at home, and the game tells about what is there.
// A stick or a button that is used earlier brings it back at once.
//
// The focus of the cross keeps the mouse in the same way, for as long as a
// window has one and the cross leads.
const float kHomeSeconds = 0.25f;
Point g_home;
float g_awaySeconds = 0;  // since the last finger was up

void leaveHome()
{
    g_awaySeconds = 0;
    if (drawnPointer.held)
        return;
    g_home = g_pointer;
    drawnPointer = { true, static_cast<i32>(g_home.x) - window::margin(), static_cast<i32>(g_home.y) };
}

void comeHome(const GiveInput& give)
{
    if (!drawnPointer.held)
        return;
    g_pointer = g_home;
    give(pointerAction(Kind::Move, g_pointer));
    drawnPointer.held = false;
}

bool fingerIsUp()
{
    return std::holds_alternative<NoFinger>(g_finger) || std::holds_alternative<RunningOut>(g_finger);
}

// Before the buttons and the sticks act.
void comeHomeInTime(float seconds, const GiveInput& give)
{
    // These two are for the drawn pointer.
    bool pointerUsed = stickIsUsed(g_pad.now.left) || (g_pad.now.buttons & (buttonZR | buttonClick));
    if (pointerUsed)
        focusLeads = false;
    if (!drawnPointer.held || !fingerIsUp())
        return;
    if (focusLeads) {
        // A button that is down is released where it was pressed.
        const u32 clicks = buttonUse | kRightButtons;
        bool clicking = ((g_pad.now.buttons | g_pad.up()) & clicks) != 0;
        if (!clicking && (!focusFrame || !focusFrame().exists))
            comeHome(give);
        return;
    }
    g_awaySeconds += seconds;
    if (pointerUsed || g_pad.now.buttons != 0 || g_awaySeconds >= kHomeSeconds)
        comeHome(give);
}

ReplayAction scrollAction(i32 dx, i32 dy)
{
    ReplayAction action;
    action.kind = Kind::Scroll;
    action.x = dx;
    action.y = dy;
    return action;
}

// The game keeps whole pixels, so the ways between them add up.
void scrollTo(Scrolling& scrolling, Point at, float seconds, const GiveInput& give)
{
    i32 dx = static_cast<i32>(at.x) - static_cast<i32>(scrolling.at.x);
    i32 dy = static_cast<i32>(at.y) - static_cast<i32>(scrolling.at.y);
    if (seconds > 0) {
        float fresh = std::min(seconds / kSpeedSeconds, 1.0f);
        scrolling.speed.x += ((at.x - scrolling.at.x) / seconds - scrolling.speed.x) * fresh;
        scrolling.speed.y += ((at.y - scrolling.at.y) / seconds - scrolling.speed.y) * fresh;
    }
    scrolling.at = at;
    if (dx || dy)
        give(scrollAction(dx, dy));
}

void endScroll(const GiveInput& give)
{
    ReplayAction action;
    action.kind = Kind::ScrollEnd;
    give(action);
    g_finger = NoFinger {};
}

// The finger that scrolled is up.
void letGo(const Scrolling& scrolling, const GiveInput& give)
{
    float speed = std::hypot(scrolling.speed.x, scrolling.speed.y);
    if (speed < kRunsOut) {
        endScroll(give);
        return;
    }
    float kept = std::min(1.0f, kFastestRun / speed);
    g_finger = RunningOut { { scrolling.speed.x * kept, scrolling.speed.y * kept } };
}

void runOut(RunningOut& running, float seconds, const GiveInput& give)
{
    running.rest.x += running.speed.x * seconds;
    running.rest.y += running.speed.y * seconds;
    i32 dx = static_cast<i32>(running.rest.x);
    i32 dy = static_cast<i32>(running.rest.y);
    running.rest.x -= dx;
    running.rest.y -= dy;
    if (dx || dy)
        give(scrollAction(dx, dy));
    float kept = std::exp(-seconds / kRunSeconds);
    running.speed.x *= kept;
    running.speed.y *= kept;
    if (std::hypot(running.speed.x, running.speed.y) < kStops || g_pad.down())
        endScroll(give);
}

void allFingersUp(float seconds, const GiveInput& give)
{
    if (const Resting* resting = std::get_if<Resting>(&g_finger)) {
        leaveHome();
        g_pointer = resting->start;
        give(pointerAction(Kind::LeftDown, g_pointer));
        give(pointerAction(Kind::LeftUp, g_pointer));
    } else if (std::holds_alternative<Dragging>(g_finger)) {
        give(pointerAction(Kind::LeftUp, g_pointer));
    } else if (std::holds_alternative<Describing>(g_finger)) {
        give(pointerAction(Kind::RightUp, g_pointer));
    } else if (Scrolling* scrolling = std::get_if<Scrolling>(&g_finger)) {
        letGo(*scrolling, give);
        return;
    } else if (RunningOut* running = std::get_if<RunningOut>(&g_finger)) {
        runOut(*running, seconds, give);
        return;
    }
    g_finger = NoFinger {};
}

// A second finger takes nothing from a drag or a description, which may
// have a window open.
bool mayPinch()
{
    return !std::holds_alternative<Dragging>(g_finger)
        && !std::holds_alternative<Describing>(g_finger)
        && !std::holds_alternative<Ignored>(g_finger);
}

// The whole steps from one distance of two fingers to another. The first goes
// along with them.
i32 pinchSteps(float& from, float to)
{
    i32 steps = 0;
    for (; to >= from * kPinchStep; ++steps)
        from *= kPinchStep;
    for (; to <= from / kPinchStep; --steps)
        from /= kPinchStep;
    return steps;
}

void pinch(Point one, Point other, const GiveInput& give)
{
    float apart = std::max(std::hypot(one.x - other.x, one.y - other.y), kLeastApart);
    Pinching* pinching = std::get_if<Pinching>(&g_finger);
    if (!pinching) {
        if (std::holds_alternative<Scrolling>(g_finger) || std::holds_alternative<RunningOut>(g_finger))
            endScroll(give);
        g_finger = Pinching { apart };
        return;
    }
    const i32 steps = pinchSteps(pinching->apart, apart);
    if (steps == 0)
        return;
    ReplayAction action = pointerAction(Kind::Zoom, { (one.x + other.x) / 2, (one.y + other.y) / 2 });
    action.steps = steps;
    give(action);
}

bool gameScrollsAt(Point at)
{
    // The game counts from the edge of its own 800 pixels.
    return scrollsAt && scrollsAt(static_cast<i32>(at.x) - window::margin(), static_cast<i32>(at.y));
}

// passed is the whole time since the last call, which the speed of a finger
// needs; seconds is no longer than one slow frame.
void followFinger(float seconds, float passed, const GiveInput& give)
{
    const Devices& devices = g_pad.now;
    if (devices.fingers == 0) {
        allFingersUp(seconds, give);
        return;
    }
    Point at = clamped(devices.finger[0]);
    if (devices.fingers > 1 && mayPinch()) {
        pinch(at, clamped(devices.finger[1]), give);
        return;
    }

    if (fingerIsUp()) {
        if (std::holds_alternative<RunningOut>(g_finger))
            endScroll(give);
        pointerIsFinger = true;
        focusLeads = false;
        g_finger = Resting { at, 0 };
    } else if (Resting* resting = std::get_if<Resting>(&g_finger)) {
        resting->seconds += seconds;
        Point start = resting->start;
        if (std::hypot(at.x - start.x, at.y - start.y) > kRestPixels) {
            if (gameScrollsAt(start)) {
                // The game tells about what is under the pointer, which is
                // not there.
                comeHome(give);
                give(pointerAction(Kind::ScrollStart, start));
                // The way so far counts, so that the map stays under the
                // finger. It says nothing about the finger's speed.
                Scrolling scrolling = { start, { 0, 0 } };
                scrollTo(scrolling, at, 0, give);
                g_finger = scrolling;
                return;
            }
            leaveHome();
            give(pointerAction(Kind::LeftDown, start));
            g_pointer = at;
            give(pointerAction(Kind::Move, g_pointer));
            g_finger = Dragging {};
        } else if (resting->seconds >= kRestSeconds) {
            leaveHome();
            g_pointer = start;
            give(pointerAction(Kind::RightDown, g_pointer));
            g_finger = Describing {};
        }
    } else if (Scrolling* scrolling = std::get_if<Scrolling>(&g_finger)) {
        scrollTo(*scrolling, at, passed, give);
    } else if (std::holds_alternative<Pinching>(g_finger)) {
        g_finger = Ignored {};
    } else if (std::holds_alternative<Dragging>(g_finger)
               && (at.x != g_pointer.x || at.y != g_pointer.y)) {
        g_pointer = at;
        give(pointerAction(Kind::Move, g_pointer));
    }
}

// --- The map and lists with the right stick, the world view with the cross ----

// Pixels a second, with the stick all the way over. The rows of a list are to
// be read.
const float kMapSpeed = 1100.0f;
const float kListSpeed = 450.0f;

// The map moves as under a finger that goes the other way:
//
//     stick  o-->     map  <--     what lies to the right comes into view
struct MapScroll {
    bool going = false;
    Screen screen = Screen::Other;
    Point rest = { 0, 0 };  // the part of a pixel that is not given yet
};
MapScroll g_mapScroll;

const u32 kCross = buttonLeft | buttonUp | buttonRight | buttonDown;
// The part of the stick's highest speed.
const float kCrossSpeed = 0.6f;

// The cross moves the world view, which has no use for the arrow keys. On the
// adventure map those move the hero.
bool crossMovesMap()
{
    return screen() == Screen::WorldView;
}

// A stick that is pushed nearly straight, up to about 14 degrees aside, moves
// the map straight.
Stick straightened(Stick stick)
{
    const float kAside = 0.25f;  // of the longer part
    if (std::abs(stick.x) < std::abs(stick.y) * kAside)
        stick.x = 0;
    else if (std::abs(stick.y) < std::abs(stick.x) * kAside)
        stick.y = 0;
    return stick;
}

// How fast the player wants to see what lies to the right and below, each
// -1 to 1.
Point mapWay()
{
    const Stick stick = straightened(g_pad.now.right);
    if (const float part = stickPart(stick); part > 0 && stickIsUsed(stick)) {
        const float scale = part / stickWay(stick);
        return { stick.x * scale, stick.y * scale };
    }
    if (!crossMovesMap())
        return { 0, 0 };
    const u32 held = g_pad.now.buttons;
    const auto axis = [held](u32 less, u32 more) {
        return static_cast<float>(((held & more) != 0) - ((held & less) != 0));
    };
    const float x = axis(buttonLeft, buttonRight);
    const float y = axis(buttonUp, buttonDown);
    const float scale = kCrossSpeed / std::max(std::hypot(x, y), 1.0f);
    return { x * scale, y * scale };
}

// The list under the pointer, or else the window's.
std::optional<Point> listToScroll()
{
    if (gameScrollsAt(g_pointer))
        return g_pointer;
    i32 x = 0;
    i32 y = 0;
    if (!listPlace || !listPlace(x, y))
        return std::nullopt;
    return Point { static_cast<float>(x + window::margin()), static_cast<float>(y) };
}

void scrollMap(float seconds, const GiveInput& give)
{
    const Point way = mapWay();
    const Screen now = screen();
    const bool map = now == Screen::Map || now == Screen::WorldView;
    const bool pushed = (way.x != 0 || way.y != 0) && fingerIsUp() && now != Screen::Battle;
    // Another screen ends it and begins its own.
    const bool goesOn = pushed && g_mapScroll.going && g_mapScroll.screen == now;
    const std::optional<Point> from = !pushed || g_mapScroll.going ? std::nullopt
        : map ? g_pointer : listToScroll();
    if (!goesOn && !from) {
        if (g_mapScroll.going) {
            ReplayAction action;
            action.kind = Kind::ScrollEnd;
            give(action);
        }
        g_mapScroll = MapScroll();
        return;
    }
    if (!g_mapScroll.going) {
        if (std::holds_alternative<RunningOut>(g_finger))
            endScroll(give);
        // What the frame marks moves away beneath it.
        focusLeads = false;
        comeHome(give);
        give(pointerAction(Kind::ScrollStart, *from));
        g_mapScroll.going = true;
        g_mapScroll.screen = now;
    }
    Point& rest = g_mapScroll.rest;
    const float speed = map ? kMapSpeed : kListSpeed;
    rest.x -= way.x * speed * seconds;
    rest.y -= way.y * speed * seconds;
    const i32 dx = static_cast<i32>(rest.x);
    const i32 dy = static_cast<i32>(rest.y);
    rest.x -= dx;
    rest.y -= dy;
    if (dx || dy)
        give(scrollAction(dx, dy));
}

// --- The touchpad of a gamepad ---------------------------------------------------

// The player does not see where a finger is on it, so it works as a laptop's:
//
//     none --one---> pointing    moves the pointer
//       |  --two---> undecided --both go one way------> scrolling
//       |                      --nearer or further----> scaling
//       +<-- all up --- done <-- one of the two is up
//
// Ways count in the touchpad's width. A thumb that only rests there moves
// nothing.
const float kPadRest = 0.015f;
const float kPadDecides = 0.03f;
const float kPadLeastApart = 0.08f;
// Pixels for the whole width: slowly, and at kPadFastWay widths a second.
const float kPadPointer = 450.0f;
const float kPadFarPointer = 1300.0f;
const float kPadFastWay = 2.5f;
const float kPadScroll = 900.0f;

struct PadPointing {
    Point at;
    float speed = 0;
    bool moves = false;
};
struct PadUndecided {
    Point middle;
    float apart;
};
struct PadScrolling {
    Point begun;  // on the touchpad
    Point from;   // on the picture
};
struct PadScaling {
    float apart;
};
struct PadDone {};
std::variant<NoFinger, PadPointing, PadUndecided, PadScrolling, PadScaling, PadDone> g_padTouch;

void pointByPad(PadPointing& pointing, Point at, float passed, const GiveInput& give)
{
    // A press moves the finger a little, and the click is to stay in place.
    if (g_pad.down() & buttonClick)
        pointing = { at };
    const float dx = at.x - pointing.at.x;
    const float dy = at.y - pointing.at.y;
    if (!pointing.moves && std::hypot(dx, dy) < kPadRest)
        return;
    pointing.at = at;
    if (!pointing.moves) {
        // The way that decided it is not one to go.
        pointing.moves = true;
        return;
    }
    if (passed > 0)
        pointing.speed += (std::hypot(dx, dy) / passed - pointing.speed) * std::min(passed / kSpeedSeconds, 1.0f);
    if (dx == 0 && dy == 0)
        return;
    const float fast = std::min(pointing.speed / kPadFastWay, 1.0f);
    const float scale = kPadPointer + (kPadFarPointer - kPadPointer) * fast;
    focusLeads = false;
    comeHome(give);
    pointerIsFinger = false;
    const Point next = clamped({ g_pointer.x + dx * scale, g_pointer.y + dy * scale });
    const bool moved = static_cast<i32>(next.x) != static_cast<i32>(g_pointer.x)
        || static_cast<i32>(next.y) != static_cast<i32>(g_pointer.y);
    g_pointer = next;
    if (moved)
        give(pointerAction(Kind::Move, g_pointer));
}

bool onMap()
{
    return screen() == Screen::Map || screen() == Screen::WorldView;
}

void decidePad(const PadUndecided& undecided, Point middle, float apart, const GiveInput& give)
{
    const float way = std::hypot(middle.x - undecided.middle.x, middle.y - undecided.middle.y);
    const float change = std::abs(apart - undecided.apart);
    if (std::max(way, change) < kPadDecides)
        return;
    if (change > way) {
        if (onMap())
            g_padTouch = PadScaling { undecided.apart };
        else
            g_padTouch = PadDone {};
        return;
    }
    const std::optional<Point> from = onMap() ? g_pointer : listToScroll();
    if (!from || g_mapScroll.going || !fingerIsUp()) {
        g_padTouch = PadDone {};
        return;
    }
    focusLeads = false;
    comeHome(give);
    // The pointer may have come from elsewhere.
    const Point begins = onMap() ? g_pointer : *from;
    give(pointerAction(Kind::ScrollStart, begins));
    g_finger = Scrolling { begins, { 0, 0 } };
    g_padTouch = PadScrolling { middle, begins };
}

void scaleByPad(PadScaling& scaling, float apart, const GiveInput& give)
{
    const i32 steps = pinchSteps(scaling.apart, apart);
    if (steps == 0)
        return;
    const Point middle = { 304.0f + window::margin(), 270 };
    ReplayAction action = pointerAction(Kind::Zoom, gameScrollsAt(g_pointer) ? g_pointer : middle);
    action.steps = steps;
    give(action);
}

// True while it scrolls, as the finger of a touch screen does.
bool followPad(float passed, const GiveInput& give)
{
    const Devices& devices = g_pad.now;
    if (devices.padFingers > 0 && std::holds_alternative<RunningOut>(g_finger))
        endScroll(give);
    Scrolling* scrolling = std::get_if<Scrolling>(&g_finger);
    if (devices.padFingers < 2) {
        if (std::holds_alternative<PadScrolling>(g_padTouch) && scrolling)
            letGo(*scrolling, give);
        if (devices.padFingers == 0) {
            g_padTouch = NoFinger {};
            return false;
        }
        if (std::holds_alternative<NoFinger>(g_padTouch))
            g_padTouch = PadPointing { devices.padFinger[0] };
        else if (PadPointing* pointing = std::get_if<PadPointing>(&g_padTouch))
            pointByPad(*pointing, devices.padFinger[0], passed, give);
        else
            g_padTouch = PadDone {};
        return false;
    }
    const Point one = devices.padFinger[0];
    const Point other = devices.padFinger[1];
    const Point middle = { (one.x + other.x) / 2, (one.y + other.y) / 2 };
    const float apart = std::max(std::hypot(one.x - other.x, one.y - other.y), kPadLeastApart);
    if (std::holds_alternative<NoFinger>(g_padTouch) || std::holds_alternative<PadPointing>(g_padTouch)) {
        g_padTouch = PadUndecided { middle, apart };
    } else if (const PadUndecided* undecided = std::get_if<PadUndecided>(&g_padTouch)) {
        decidePad(PadUndecided(*undecided), middle, apart, give);
    } else if (PadScaling* scaling = std::get_if<PadScaling>(&g_padTouch)) {
        scaleByPad(*scaling, apart, give);
    } else if (const PadScrolling* pad = std::get_if<PadScrolling>(&g_padTouch); pad && scrolling) {
        scrollTo(*scrolling, { pad->from.x + (middle.x - pad->begun.x) * kPadScroll,
                               pad->from.y + (middle.y - pad->begun.y) * kPadScroll }, passed, give);
    }
    return std::holds_alternative<PadScrolling>(g_padTouch);
}

// --- Held keys ----------------------------------------------------------------

// As Windows repeats a key by default.
//
//     down    0.5 s    down  down  down ...      up
//      |----------------|-----|-----|---          |
//                        1/30 s
const float kRepeatDelay = 0.5f;
const float kRepeatInterval = 1.0f / 30.0f;

// Slower where the cross moves the focus.
const float kStepInterval = 0.2f;

struct HeldKey {
    const KeyButton* button;
    float untilRepeat;
    bool steps;  // moves the focus in place of a key
};
// The key pressed last; as on a keyboard, only that one repeats.
std::optional<HeldKey> g_held;
// Buttons that stepped, moved the world view or gave the screen's own key when
// they went down. The game saw no repeating key of theirs and sees no release.
u32 g_stepping = 0;

void follow(const FocusStep& step, const GiveInput& give)
{
    if (step.pointer)
        drawnPointer.held = false;
    else
        leaveHome();
    g_pointer = clamped({ static_cast<float>(step.x + window::margin()), static_cast<float>(step.y) });
    pointerIsFinger = false;
    give(pointerAction(Kind::Move, g_pointer));
}

// The cross where a window has a focus. False where it is the arrow keys.
bool stepFocus(const KeyButton& button, const GiveInput& give)
{
    i32 dx = (button.button == buttonRight) - (button.button == buttonLeft);
    i32 dy = (button.button == buttonDown) - (button.button == buttonUp);
    if (!focusStep || (dx == 0 && dy == 0))
        return false;
    // The game counts from the edge of its own 800 pixels.
    FocusStep step = focusStep(static_cast<i32>(g_pointer.x) - window::margin(),
                               static_cast<i32>(g_pointer.y), dx, dy);
    if (!step.taken)
        return false;
    focusLeads = true;
    follow(step, give);
    if (step.click) {
        give(pointerAction(Kind::LeftDown, g_pointer));
        give(pointerAction(Kind::LeftUp, g_pointer));
    }
    if (step.key) {
        give(keyAction(Kind::KeyDown, button.key));
        give(keyAction(Kind::KeyUp, button.key));
    }
    return true;
}

// A window that opens has a focus from the start.
void keepFocusInWindow(const GiveInput& give)
{
    if (!focusLeads || !keepFocus)
        return;
    FocusStep step = keepFocus(static_cast<i32>(g_pointer.x) - window::margin(),
                               static_cast<i32>(g_pointer.y));
    if (step.taken)
        follow(step, give);
}

void repeatingKeys(float seconds, const GiveInput& give)
{
    if (g_held) {
        g_held->untilRepeat -= seconds;
        if (!(g_pad.now.buttons & g_held->button->button)) {
            g_held.reset();
        } else if (g_held->untilRepeat <= 0 && g_held->steps) {
            // What opened meanwhile does not get the rest of the press.
            if (stepFocus(*g_held->button, give))
                g_held->untilRepeat = kStepInterval;
            else
                g_held.reset();
        } else if (g_held->untilRepeat <= 0) {
            give(keyAction(Kind::KeyDown, g_held->button->key));
            // One a poll at most: a busy game does not catch up.
            g_held->untilRepeat = kRepeatInterval;
        }
    }
    for (const KeyButton& button : kRepeatingButtons) {
        if ((g_pad.down() & button.button)
            && (screenKey(button.button) || ((button.button & kCross) && crossMovesMap()))) {
            g_stepping |= button.button;
        } else if (g_pad.down() & button.button) {
            bool steps = stepFocus(button, give);
            if (steps)
                g_stepping |= button.button;
            else
                give(keyAction(Kind::KeyDown, button.key));
            g_held = HeldKey { &button, kRepeatDelay, steps };
        }
        if (g_pad.up() & button.button) {
            if (!(g_stepping & button.button))
                give(keyAction(Kind::KeyUp, button.key));
            g_stepping &= ~button.button;
        }
    }
}

// --- The buttons ----------------------------------------------------------------

// Buttons that closed the keyboard and are still down. They are not meant for
// the game, which sees neither their press nor their release.
u32 g_unseen = 0;

void readButtons()
{
    g_pad.before = g_pad.now.buttons;
    g_pad.now = readDevices();
    g_unseen &= g_pad.now.buttons;
    g_pad.now.buttons &= ~g_unseen;
}

void buttons(u32 mask, Kind down, Kind up, const GiveInput& give)
{
    bool now = (g_pad.now.buttons & mask) != 0;
    bool before = (g_pad.before & mask) != 0;
    if (now != before)
        give(pointerAction(now ? down : up, g_pointer));
}

// Use clicks what has the focus, or else what is under the pointer. The mouse is
// there. With a message open and no button of it at the mouse, and on what is
// chosen already, it gives the answer's key instead.
enum class Press { None, Click, Answer };
Press g_press = Press::None;
const char* g_answer = "";

void pressUse(const GiveInput& give)
{
    if (g_pad.down() & buttonUse) {
        PointerSpot spot = spotUnderPointer();
        g_press = spot.confirms ? Press::Answer : Press::Click;
        g_answer = spot.answer;
        if (g_press == Press::Answer)
            give(keyAction(Kind::KeyDown, g_answer));
        else if (g_press == Press::Click)
            give(pointerAction(Kind::LeftDown, g_pointer));
    }
    if (g_pad.up() & buttonUse) {
        if (g_press == Press::Answer)
            give(keyAction(Kind::KeyUp, g_answer));
        else if (g_press == Press::Click)
            give(pointerAction(Kind::LeftUp, g_pointer));
        g_press = Press::None;
    }
}

// What a button's press gave, so that its release is of the same key even when
// another screen has opened.
struct Pressed {
    u32 button;
    const KeyButton* key;
};
Pressed g_pressed[std::size(kKeyButtons)] = {};

void scaleWorld(i32 steps, const GiveInput& give)
{
    // The middle of the world view's map, for a pointer beside it.
    const Point middle = { 304.0f + window::margin(), 270 };
    ReplayAction action = pointerAction(Kind::Scale, gameScrollsAt(g_pointer) ? g_pointer : middle);
    action.steps = steps;
    give(action);
}

void pressKeys(const GiveInput& give)
{
    for (std::size_t i = 0; i < std::size(kKeyButtons); ++i) {
        const u32 button = kKeyButtons[i].button;
        if (g_pad.down() & button) {
            const bool scales = button == buttonL || button == buttonR;
            if (scales && screen() == Screen::WorldView) {
                scaleWorld(button == buttonR ? 1 : -1, give);
            } else {
                const KeyButton* own = screenKey(button);
                const KeyButton* key = own ? own : &kKeyButtons[i];
                if (key->key) {
                    g_pressed[i] = { button, key };
                    give(keyAction(Kind::KeyDown, key->key, key->typed));
                }
            }
        }
        if ((g_pad.up() & button) && g_pressed[i].key) {
            give(keyAction(Kind::KeyUp, g_pressed[i].key->key));
            g_pressed[i].key = nullptr;
        }
    }
}

// ZR clicks at the drawn pointer, but on the map, where Use does that already.
const KeyButton* g_rightTrigger = nullptr;

void pressZR(const GiveInput& give)
{
    if (g_pad.down() & buttonZR) {
        g_rightTrigger = screenKey(buttonZR);
        if (g_rightTrigger)
            give(keyAction(Kind::KeyDown, g_rightTrigger->key, g_rightTrigger->typed));
        else
            give(pointerAction(Kind::LeftDown, g_pointer));
    }
    if (g_pad.up() & buttonZR) {
        if (g_rightTrigger)
            give(keyAction(Kind::KeyUp, g_rightTrigger->key));
        else
            give(pointerAction(Kind::LeftUp, g_pointer));
        g_rightTrigger = nullptr;
    }
}

// A press that began on the map and stays there.
//
//     down -- up                         K
//     down ---- 0.6 s ---- E, once ---- up
float g_untilTurnEnds = 0;

void holdToEndTurn(float seconds, const GiveInput& give)
{
    if (g_pad.down() & kEndTurnButton)
        g_untilTurnEnds = kEndTurnSeconds;
    if (g_untilTurnEnds <= 0)
        return;
    const bool onMap = screen() == Screen::Map;
    if (!(g_pad.now.buttons & kEndTurnButton) || !onMap) {
        g_untilTurnEnds = 0;
        if (onMap) {
            give(keyAction(Kind::KeyDown, "K", kNotForText));
            give(keyAction(Kind::KeyUp, "K"));
        }
        return;
    }
    g_untilTurnEnds -= seconds;
    if (g_untilTurnEnds <= 0) {
        give(keyAction(Kind::KeyDown, "E", kNotForText));
        give(keyAction(Kind::KeyUp, "E"));
    }
}

// On the map L goes to the next hero and R to the next town. Held, they open
// the one that is chosen:
//
//     down -- up          H or T, the next one
//     down ---- 0.4 s     Return, which opens it
//
// Return opens a hero as well as a town, so with the other kind chosen H or T
// goes first, and Return follows once the game has done that. No hero is
// chosen when none can move.
struct Opener {
    u32 button;
    const char* next;
    Selected kind;
};
const Opener kOpeners[] = {
    { buttonL, "H", Selected::Hero },
    { buttonR, "T", Selected::Town },
};
const float kOpenSeconds = 0.4f;
const float kChooseSeconds = 0.5f;

struct Opening {
    enum class Step { Held, Choosing };
    const Opener* by;
    Step step = Step::Held;
    float seconds = 0;  // in this step
};
std::optional<Opening> g_opening;

void openByHolding(float seconds, const GiveInput& give)
{
    for (const Opener& opener : kOpeners) {
        if ((g_pad.down() & opener.button) && screen() == Screen::Map)
            g_opening = Opening { &opener };
    }
    if (!g_opening)
        return;
    if (screen() != Screen::Map) {
        g_opening.reset();
        return;
    }
    const auto press = [&](const char* key, std::uint32_t typed) {
        give(keyAction(Kind::KeyDown, key, typed));
        give(keyAction(Kind::KeyUp, key));
    };
    g_opening->seconds += seconds;
    const bool chosen = selected && selected() == g_opening->by->kind;
    if (g_opening->step == Opening::Step::Choosing) {
        if (chosen)
            press("Return", 0);
        if (chosen || g_opening->seconds >= kChooseSeconds)
            g_opening.reset();
    } else if (!(g_pad.now.buttons & g_opening->by->button)) {
        press(g_opening->by->next, kNotForText);
        g_opening.reset();
    } else if (g_opening->seconds >= kOpenSeconds) {
        if (chosen) {
            press("Return", 0);
            g_opening.reset();
        } else {
            press(g_opening->by->next, kNotForText);
            g_opening = Opening { g_opening->by, Opening::Step::Choosing };
        }
    }
}

}

void start()
{
    g_pad = {};
    g_lastTime = readDevices().time;
}

void comeBackFromKeyboard()
{
    const Devices devices = readDevices();
    // What the game saw go down before is still to be released.
    g_unseen = devices.buttons & ~g_pad.now.buttons;
    if (std::holds_alternative<NoFinger>(g_finger) && devices.fingers > 0)
        g_finger = Ignored {};
    g_held.reset();
    // The time in the keyboard is not a long push of a stick.
    g_lastTime = devices.time;
}

bool poll(i32 pointerX, i32 pointerY, const GiveInput& give)
{
    readButtons();
    // A game that computed for long does not make the pointer jump.
    float passed = static_cast<float>(g_pad.now.time - g_lastTime) / 1e9f;
    float seconds = std::min(passed, 0.05f);
    g_lastTime = g_pad.now.time;
    // A mouse or the game itself may have moved the pointer since.
    // Its place counts at once, and a finger's tap does not bring it back.
    const bool moved = pointerX != static_cast<i32>(g_pointer.x) || pointerY != static_cast<i32>(g_pointer.y);
    if (moved) {
        g_pointer = { static_cast<float>(pointerX), static_cast<float>(pointerY) };
        drawnPointer.held = false;
        pointerIsFinger = false;
        focusLeads = false;
    }

    comeHomeInTime(seconds, give);
    moveByStick(seconds, give);
    keepFocusInWindow(give);
    pressUse(give);
    pressZR(give);
    buttons(kRightButtons, Kind::RightDown, Kind::RightUp, give);
    buttons(buttonClick, Kind::LeftDown, Kind::LeftUp, give);
    pressKeys(give);
    holdToEndTurn(seconds, give);
    openByHolding(seconds, give);
    scrollMap(seconds, give);
    repeatingKeys(seconds, give);
    if (!followPad(passed, give))
        followFinger(seconds, passed, give);
    return moved;
}

}
