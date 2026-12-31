// The scripted test driver (testdriver.h). The script language and the
// files it writes are described in docs/hd-testing.md.
//
// A script is a list of lines. Each line is a command and its arguments,
// separated by spaces; a # starts a comment. The driver reads the next
// line whenever the game asks for input and finds none, and goes on until
// a line makes it wait. Input commands become steps, one key or button
// event each; a step reaches the game on the next pass through the
// message pump, the way a key the player presses does, and the next step
// waits until the game has taken it and asks for input again.
//
//   game:  ... pump  input?  pump  input?  pump  input?  pump ...
//   step:           queue -> deliver ------> taken, next line
#include "testdriver.h"

#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <string>
#include <typeinfo>
#include <vector>
#include "platform.h"
#include "Platform/Input.h"
#include "Platform/Window.h"

#include "basemgr.h"
#include "bitmap16.h"
#include "exec.h"
#include "hdoptions.h"
#include "misc.h"
#include "rmg_request.h"
#include "screengeometry.h"
#include "truecolor.h"
#include "window.h"
#include "winmgr.h"

// The window manager names its private list of windows to this class.
class TTestDriver {
public:
    static heroWindow* BottomWindow() { return gpWindowManager->headWindow; }
    static heroWindow* TopWindow() { return gpWindowManager->tailWindow; }
};

namespace {

enum EDriverState { DRIVER_UNREAD, DRIVER_OFF, DRIVER_ON };

// Exit codes of a script.
enum EExitCode {
    EXIT_PASSED = 0,
    EXIT_ASSERTION_FAILED = 1,
    EXIT_SCRIPT_ERROR = 2,
    EXIT_TIMEOUT = 3
};

// What the script waits for before its next step or line.
enum EWait {
    WAIT_NOTHING,
    // A step waits for the next pass through the message pump.
    WAIT_DELIVERY,
    // A delivered step waits until the game asks for input again.
    WAIT_TAKEN,
    // A window of the named class is on top.
    WAIT_WINDOW,
    // The game has asked for input, with none queued, for a span.
    WAIT_IDLE,
    // A span of virtual time has passed.
    WAIT_TIME
};

// The clock starts here rather than at zero: timers the game leaves at
// zero are then long past.
const u32 kStartTime = 1000000;
// The game must ask for input at least this often to count as idle.
const u32 kIdleGap = 50;
// A wait ends with a failure after this much virtual time.
const u32 kDefaultTimeout = 120000;
// How long "wait idle" waits when the line does not say.
const i32 kDefaultIdle = 100;
// For a wait that has no span, or that cannot run out.
const u32 kNoSpan = 0;
const u32 kNoTimeout = 0;
// A time before the clock starts, for what has not happened yet.
const u32 kNever = 0;
// The game's main thread may read the clock this often between two passes
// through the message pump before the clock moves on by itself.
const u32 kReadsPerTick = 100000;

// A key and the characters it types on a US keyboard, alone and with Shift;
// 0 for a key that types none. The keys of the keypad share the numbers of
// the cursor keys, as they do for the game.
struct TKey {
    const char* name;
    platform::Key key;
    char typed;
    char typedWithShift;
};

const char kNoCharacter = '\0';

const TKey kKeys[] = {
    {"esc", platform::keyEscape, kNoCharacter, kNoCharacter},
    {"escape", platform::keyEscape, kNoCharacter, kNoCharacter},
    {"minus", platform::keyMinus, '-', '_'},
    {"equals", platform::keyEquals, '=', '+'},
    {"backspace", platform::keyBackspace, kNoCharacter, kNoCharacter},
    {"tab", platform::keyTab, kNoCharacter, kNoCharacter},
    {"lbracket", platform::keyLeftBracket, '[', '{'},
    {"rbracket", platform::keyRightBracket, ']', '}'},
    {"enter", platform::keyEnter, kNoCharacter, kNoCharacter},
    {"return", platform::keyEnter, kNoCharacter, kNoCharacter},
    {"ctrl", platform::keyControl, kNoCharacter, kNoCharacter},
    {"semicolon", platform::keySemicolon, ';', ':'},
    {"apostrophe", platform::keyApostrophe, '\'', '"'},
    {"grave", platform::keyGrave, '`', '~'},
    {"shift", platform::keyLeftShift, kNoCharacter, kNoCharacter},
    {"backslash", platform::keyBackslash, '\\', '|'},
    {"comma", platform::keyComma, ',', '<'},
    {"period", platform::keyPeriod, '.', '>'},
    {"slash", platform::keySlash, '/', '?'},
    {"rshift", platform::keyRightShift, kNoCharacter, kNoCharacter},
    {"alt", platform::keyAlt, kNoCharacter, kNoCharacter},
    {"space", platform::keySpace, ' ', ' '},
    {"f1", platform::keyF1, kNoCharacter, kNoCharacter},
    {"f2", platform::keyF2, kNoCharacter, kNoCharacter},
    {"f3", platform::keyF3, kNoCharacter, kNoCharacter},
    {"f4", platform::keyF4, kNoCharacter, kNoCharacter},
    {"f5", platform::keyF5, kNoCharacter, kNoCharacter},
    {"f6", platform::keyF6, kNoCharacter, kNoCharacter},
    {"f7", platform::keyF7, kNoCharacter, kNoCharacter},
    {"f8", platform::keyF8, kNoCharacter, kNoCharacter},
    {"f9", platform::keyF9, kNoCharacter, kNoCharacter},
    {"f10", platform::keyF10, kNoCharacter, kNoCharacter},
    {"f11", platform::keyF11, kNoCharacter, kNoCharacter},
    {"f12", platform::keyF12, kNoCharacter, kNoCharacter},
    {"kp7", platform::keyHome, kNoCharacter, kNoCharacter},
    {"kp8", platform::keyUp, kNoCharacter, kNoCharacter},
    {"kp9", platform::keyPageUp, kNoCharacter, kNoCharacter},
    {"kpminus", platform::keyKeypadMinus, kNoCharacter, kNoCharacter},
    {"kp4", platform::keyLeft, kNoCharacter, kNoCharacter},
    {"kp5", platform::keyKeypad5, kNoCharacter, kNoCharacter},
    {"kp6", platform::keyRight, kNoCharacter, kNoCharacter},
    {"kpplus", platform::keyKeypadPlus, kNoCharacter, kNoCharacter},
    {"kp1", platform::keyEnd, kNoCharacter, kNoCharacter},
    {"kp2", platform::keyDown, kNoCharacter, kNoCharacter},
    {"kp3", platform::keyPageDown, kNoCharacter, kNoCharacter},
    {"kp0", platform::keyInsert, kNoCharacter, kNoCharacter},
    {"home", platform::keyHome, kNoCharacter, kNoCharacter},
    {"up", platform::keyUp, kNoCharacter, kNoCharacter},
    {"pageup", platform::keyPageUp, kNoCharacter, kNoCharacter},
    {"left", platform::keyLeft, kNoCharacter, kNoCharacter},
    {"right", platform::keyRight, kNoCharacter, kNoCharacter},
    {"end", platform::keyEnd, kNoCharacter, kNoCharacter},
    {"down", platform::keyDown, kNoCharacter, kNoCharacter},
    {"pagedown", platform::keyPageDown, kNoCharacter, kNoCharacter},
    {"insert", platform::keyInsert, kNoCharacter, kNoCharacter},
    {"delete", platform::keyDelete, kNoCharacter, kNoCharacter}
};
const i32 kNamedKeyCount = sizeof(kKeys) / sizeof(kKeys[0]);

// Letters and digits, in the order of their scan codes.
const i32 kLetterRowCount = 3;
const char kLetterRows[kLetterRowCount][sizeof("qwertyuiop")]
    = {"qwertyuiop", "asdfghjkl", "zxcvbnm"};
const platform::Key kLetterRowKeys[kLetterRowCount]
    = {platform::keyQ, platform::keyA, platform::keyZ};
const char kDigits[] = "1234567890";
const char kShiftedDigits[] = "!@#$%^&*()";

// Room for a line of a script; a longer one is read as two.
const i32 kLongestScriptLine = 1024;

// Before the first line of the script runs. The lines count from one.
const i32 kNoLine = 0;

// X Y W H: a rectangle of the screen, as "dump" and "assert" take it.
enum EBox { BOX_X, BOX_Y, BOX_WIDTH, BOX_HEIGHT, BOX_NUMBERS };

// Where the words of a line stand, and how many there are:
//
//   0        1        2      3  4  5  6
//   wait     window   CLASS  [timeout MS]
//   wait     idle     [MS]   [timeout MS]
//   wait     time     MS
//   click    X        Y      [right] [shift] [hold MS]...
//   wheel    X        Y      NOTCHES
//   dump     frame    NAME   [mask X Y W H]...
//   assert   absent   X      Y  W  H  RRGGBB
//   setup    town     TYPE
//   seed     N
enum ELineWord {
    WORD_COMMAND,
    // The first argument; for a command of several kinds, the kind.
    WORD_ARGUMENT,
    WORD_KIND = WORD_ARGUMENT,
    // The command and one argument.
    WORDS_WITH_ARGUMENT,

    // The window's class or the milliseconds, and what may follow.
    WORD_WAIT_VALUE = WORD_KIND + 1,
    WORD_WAIT_TIMEOUT,

    WORD_POINTER_X = WORD_ARGUMENT,
    WORD_POINTER_Y,
    WORD_POINTER_OPTIONS,

    WORD_WHEEL_NOTCHES = WORD_POINTER_OPTIONS,
    WHEEL_WORDS,

    WORD_DUMP_NAME = WORD_KIND + 1,
    WORD_DUMP_MASKS,

    WORD_ASSERT_BOX = WORD_KIND + 1,
    WORD_ASSERT_COLOUR = WORD_ASSERT_BOX + BOX_NUMBERS,
    ASSERT_WORDS
};

// The words of an option with numbers.
enum EOptionWords {
    // timeout MS
    TIMEOUT_WORDS = 2,
    // mask X Y W H
    MASK_WORDS = 1 + BOX_NUMBERS
};

// The digits of a colour, RRGGBB.
const size_t kColourDigits = 6;

// One event of an input command.
struct TStep {
    enum EKind {
        KEY_DOWN,
        KEY_UP,
        MOVE,
        BUTTON_DOWN,
        BUTTON_UP,
        WHEEL,
        // Carry out g_setup.
        SETUP,
        // Let virtual time pass with the keys and buttons as they are.
        HOLD
    };
    enum EButton { LEFT_BUTTON, RIGHT_BUTTON, MIDDLE_BUTTON };
    enum ENotch { TOWARDS_USER = -1, AWAY_FROM_USER = 1 };
    EKind kind;
    TKey key;
    // An EButton; for a wheel step the ENotch it turns.
    i32 button;
    i32 x;
    i32 y;
    u32 span;
};

typedef std::vector<std::string> TWords;

EDriverState g_state = DRIVER_UNREAD;
FILE* g_log = NULL;
std::string g_outputFolder;

std::vector<TWords> g_lines;
std::vector<i32> g_lineNumbers;
size_t g_nextLine = 0;
i32 g_currentLine = kNoLine;
i32 g_failedAssertions = 0;
// TestDriverFault. The game's threads take turns.
i32 g_faults = 0;

u32 g_now = kStartTime;
u32 g_frames = 0;
u32 g_readsSinceFrame = 0;
bool g_clockWarned = false;

EWait g_wait = WAIT_NOTHING;
u32 g_waitStart = kNever;
u32 g_waitSpan = kNoSpan;
u32 g_waitTimeout = kNoTimeout;
std::string g_waitName;

std::vector<TStep> g_steps;
TWords g_setup;
size_t g_nextStep = 0;

// The last time the game asked for input with none queued, and the start
// of the run of such requests it belongs to.
u32 g_lastIdle = kNever;
u32 g_idleSince = kNever;

bool g_running = false;
i32 g_mapSeed = RMG_NO_SEED;

void Log(const char* format, ...)
{
    if (!g_log)
        return;
    fprintf(g_log, "[%u %u] ", g_frames, g_now - kStartTime);
    va_list arguments;
    va_start(arguments, format);
    vfprintf(g_log, format, arguments);
    va_end(arguments);
    fputc('\n', g_log);
    fflush(g_log);
}

std::string OutputPath(const std::string& name)
{
    return g_outputFolder + name;
}

// The class of a window or manager, without the length in front.
std::string ClassName(const char* decorated)
{
    const std::string name = decorated;
    return name.substr(name.find_first_not_of("0123456789"));
}

std::string TopWindowName()
{
    if (!gpWindowManager)
        return "none";
    const heroWindow* window = TTestDriver::TopWindow();
    if (!window)
        return "none";
    return ClassName(typeid(*window).name());
}

const i32 kBitsPerByte = 8;

// Numbers in a file begin with their lowest byte.
void Put16(u8* at, u32 value)
{
    at[0] = static_cast<u8>(value);
    at[1] = static_cast<u8>(value >> kBitsPerByte);
}

void Put32(u8* at, u32 value)
{
    Put16(at, value);
    Put16(at + sizeof(u16), value >> (2 * kBitsPerByte));
}

// The start of a bitmap file, by the place of each number:
//
//   0             14                 54                 66
//   +-------------+------------------+------------------+--------- ...
//   | "BM", size, | size, format,    | red, green, blue | the rows
//   | start of    | resolution       | masks            |
//   | the rows    |                  |                  |
//   +-------------+------------------+------------------+--------- ...
enum EBitmapHeader {
    BITMAP_FILE_SIZE = 2,
    BITMAP_ROWS_START = 10,
    BITMAP_INFO_SIZE = 14,
    BITMAP_WIDTH = 18,
    BITMAP_HEIGHT = 22,
    BITMAP_PLANES = 26,
    BITMAP_PIXEL_BITS = 28,
    BITMAP_COMPRESSION = 30,
    BITMAP_ROWS_SIZE = 34,
    BITMAP_PIXELS_PER_METRE_X = 38,
    BITMAP_PIXELS_PER_METRE_Y = 42,
    BITMAP_RED_MASK = 54,
    BITMAP_GREEN_MASK = 58,
    BITMAP_BLUE_MASK = 62,
    BITMAP_HEADER_SIZE = 66
};
// The compression of rows whose channels have masks.
const u32 kBitmapWithMasks = 3;

const i32 kPixel16Bytes = sizeof(TPixel16);
const i32 kPixel32Bytes = sizeof(TPixel32);

// The size of a screen pixel and its colour channels.
struct TScreenFormat {
    i32 bytes;
    u32 red;
    u32 green;
    u32 blue;
};

// The 32-bit modes keep 8 bits a channel (truecolor.h).
void GetScreenFormat(TScreenFormat& format)
{
    format.bytes = ScreenPixelSize();
    if (format.bytes == kPixel32Bytes) {
        format.red = kPixel32RedMask;
        format.green = kPixel32GreenMask;
        format.blue = kPixel32BlueMask;
        return;
    }
    format.red = Bitmap16Bit::red_mask;
    format.green = Bitmap16Bit::green_mask;
    format.blue = Bitmap16Bit::blue_mask;
}

// Write the screen buffer as a top-down BMP with the buffer's own pixels:
// 16-bit with its channel masks, or 32-bit with the unused byte cleared.
// The masked rectangles are written black.
bool WriteScreen(const std::string& path,
                 const std::vector<RECT>& masks = std::vector<RECT>())
{
    if (!gpWindowManager || !gpWindowManager->screenBitmap)
        return false;
    Bitmap16Bit& screen = *gpWindowManager->screenBitmap;
    const u8* pixels
        = reinterpret_cast<const u8*>(screen.GetMap());
    if (!pixels)
        return false;
    TScreenFormat format;
    GetScreenFormat(format);
    const i32 width = screen.GetWidth();
    const i32 height = screen.GetHeight();
    const i32 rowBytes = width * format.bytes;
    // The rows of a bitmap file end on whole 32-bit words.
    const i32 stride = (rowBytes + 3) & ~3;
    // 72 pixels to the inch.
    const u32 pixelsPerMetre = 2835;
    u8 header[BITMAP_HEADER_SIZE] = {'B', 'M'};
    Put32(header + BITMAP_FILE_SIZE, BITMAP_HEADER_SIZE + stride * height);
    Put32(header + BITMAP_ROWS_START, BITMAP_HEADER_SIZE);
    Put32(header + BITMAP_INFO_SIZE, BITMAP_RED_MASK - BITMAP_INFO_SIZE);
    Put32(header + BITMAP_WIDTH, width);
    // Below 0: the first row of the file is the top one.
    Put32(header + BITMAP_HEIGHT, static_cast<u32>(-height));
    Put16(header + BITMAP_PLANES, 1);
    Put16(header + BITMAP_PIXEL_BITS, format.bytes * kBitsPerByte);
    Put32(header + BITMAP_COMPRESSION, kBitmapWithMasks);
    Put32(header + BITMAP_ROWS_SIZE, stride * height);
    Put32(header + BITMAP_PIXELS_PER_METRE_X, pixelsPerMetre);
    Put32(header + BITMAP_PIXELS_PER_METRE_Y, pixelsPerMetre);
    Put32(header + BITMAP_RED_MASK, format.red);
    Put32(header + BITMAP_GREEN_MASK, format.green);
    Put32(header + BITMAP_BLUE_MASK, format.blue);
    FILE* file = fopen(path.c_str(), "wb");
    if (!file)
        return false;
    fwrite(header, 1, sizeof(header), file);
    std::vector<u8> row(stride, 0);
    for (i32 y = 0; y < height; ++y) {
        memcpy(&row[0], pixels + y * screen.GetPitch(), rowBytes);
        for (size_t i = 0; i < masks.size(); ++i) {
            const RECT& mask = masks[i];
            if (y < mask.top || y >= mask.bottom)
                continue;
            const i32 left = mask.left > 0 ? mask.left : 0;
            const i32 right = mask.right < width ? mask.right : width;
            if (left < right)
                memset(&row[left * format.bytes], 0,
                       (right - left) * format.bytes);
        }
        if (format.bytes == kPixel32Bytes) {
            for (i32 x = kPixel32Bytes - 1; x < rowBytes; x += kPixel32Bytes)
                row[x] = 0;
        }
        fwrite(&row[0], 1, stride, file);
    }
    const bool written = ferror(file) == 0;
    fclose(file);
    return written;
}

// A level of 8 bits in the bits of a channel mask.
u32 ScaleToMask(u32 level, u32 mask)
{
    if (!mask)
        return 0;
    i32 shift = 0;
    while (!(mask >> shift & 1))
        ++shift;
    i32 bits = 0;
    while (bits + shift < kPixel32Bits && (mask >> (shift + bits) & 1))
        ++bits;
    return bits >= kPixel32ChannelBits
        ? level << shift
        : (level >> (kPixel32ChannelBits - bits)) << shift;
}

// CountColour's answer when there is no screen.
const i32 kNoScreen = -1;

// How many pixels of a rectangle of the screen have a colour, given as
// 0xRRGGBB and compared in the screen's own format; the first one found,
// row by row, goes to firstX and firstY.
i32 CountColour(i32 left, i32 top, i32 width, i32 height,
                u32 rgb, i32& firstX, i32& firstY)
{
    if (!gpWindowManager || !gpWindowManager->screenBitmap)
        return kNoScreen;
    Bitmap16Bit& screen = *gpWindowManager->screenBitmap;
    const u8* pixels
        = reinterpret_cast<const u8*>(screen.GetMap());
    if (!pixels)
        return kNoScreen;
    TScreenFormat format;
    GetScreenFormat(format);
    const u32 wanted = ScaleToMask(RedOfPixel32(rgb), format.red)
        | ScaleToMask(GreenOfPixel32(rgb), format.green)
        | ScaleToMask(BlueOfPixel32(rgb), format.blue);
    const u32 used = format.red | format.green | format.blue;
    // The rectangle clipped to the screen.
    const i32 right = left + width < screen.GetWidth() ? left + width
                                                       : screen.GetWidth();
    const i32 bottom = top + height < screen.GetHeight() ? top + height
                                                         : screen.GetHeight();
    if (left < 0)
        left = 0;
    if (top < 0)
        top = 0;
    i32 found = 0;
    for (i32 y = top; y < bottom; ++y) {
        const u8* row = pixels + y * screen.GetPitch();
        for (i32 x = left; x < right; ++x) {
            u32 value;
            if (format.bytes == kPixel32Bytes)
                value = *reinterpret_cast<const TPixel32*>(row + kPixel32Bytes * x);
            else
                value = *reinterpret_cast<const TPixel16*>(row + kPixel16Bytes * x);
            if ((value & used) != wanted)
                continue;
            if (!found) {
                firstX = x;
                firstY = y;
            }
            ++found;
        }
    }
    return found;
}

// The windows from the bottom up and the managers in the order they
// receive messages. The lines end as in the approved files, on any system.
bool WriteWindows(const std::string& path)
{
    FILE* file = fopen(path.c_str(), "wb");
    if (!file)
        return false;
    if (gpWindowManager) {
        for (heroWindow* window = TTestDriver::BottomWindow(); window;
             window = window->nextWindow) {
            fprintf(file, "window %s %d %d %d %d%s\r\n",
                    ClassName(typeid(*window).name()).c_str(),
                    window->x, window->y, window->width, window->height,
                    window->IsAsleep() ? " asleep" : "");
        }
    }
    if (gpExec) {
        for (baseManager* manager = gpExec->headManager; manager;
             manager = manager->nextManager) {
            fprintf(file, "manager %s %s %d\r\n",
                    ClassName(typeid(*manager).name()).c_str(),
                    manager->cMgrName, manager->status);
        }
    }
    const bool written = ferror(file) == 0;
    fclose(file);
    return written;
}

// The program ends here, whatever the game is doing.
[[noreturn]] void Quit(i32 code, const char* why)
{
    Log("quit %d: %s", code, why);
    if (g_log) {
        fclose(g_log);
        g_log = NULL;
    }
    _Exit(code);
}

[[noreturn]] void Fail(i32 code, const char* format, ...)
{
    char text[512];
    va_list arguments;
    va_start(arguments, format);
    vsnprintf(text, sizeof(text), format, arguments);
    va_end(arguments);
    Log("line %d: %s", g_currentLine, text);
    // What the screen showed, for the person reading the failure.
    WriteScreen(OutputPath("failure.bmp"));
    WriteWindows(OutputPath("failure-windows.txt"));
    Quit(code, "failed");
}

bool ParseNumber(const std::string& word, i32& value)
{
    if (word.empty())
        return false;
    char* end = NULL;
    // 0x starts a hexadecimal number.
    const i32 baseByPrefix = 0;
    value = static_cast<i32>(strtol(word.c_str(), &end, baseByPrefix));
    return *end == '\0';
}

bool FindKey(const std::string& name, TKey& key)
{
    for (i32 i = 0; i < kNamedKeyCount; ++i) {
        if (name == kKeys[i].name) {
            key = kKeys[i];
            return true;
        }
    }
    if (name.size() != 1)
        return false;
    const char c = name[0];
    for (i32 row = 0; row < kLetterRowCount; ++row) {
        const char* at = strchr(kLetterRows[row], c);
        if (at && c) {
            key.name = "letter";
            key.key = static_cast<platform::Key>(
                kLetterRowKeys[row] + (at - kLetterRows[row]));
            key.typed = c;
            key.typedWithShift = static_cast<char>(c - 'a' + 'A');
            return true;
        }
    }
    const char* digit = strchr(kDigits, c);
    if (digit && c) {
        key.name = "digit";
        key.key = static_cast<platform::Key>(platform::key1 + (digit - kDigits));
        key.typed = c;
        key.typedWithShift = kShiftedDigits[digit - kDigits];
        return true;
    }
    return false;
}

TStep KeyStep(TStep::EKind kind, const TKey& key)
{
    TStep step = {};
    step.kind = kind;
    step.key = key;
    return step;
}

// A step without a button, such as a setup, leaves it out.
TStep PointerStep(TStep::EKind kind, i32 x, i32 y,
                  i32 button = TStep::LEFT_BUTTON)
{
    TStep step = {};
    step.kind = kind;
    step.x = x;
    step.y = y;
    step.button = button;
    return step;
}

TStep HoldStep(u32 span)
{
    TStep step = {};
    step.kind = TStep::HOLD;
    step.span = span;
    return step;
}

// "shift+ctrl+s": the modifiers go down in order, the key is pressed and
// released, and the modifiers come up in reverse order.
bool AddKeyChord(const std::string& chord)
{
    std::vector<TKey> keys;
    size_t start = 0;
    for (;;) {
        const size_t plus = chord.find('+', start);
        const std::string name = chord.substr(start, plus == std::string::npos
                                                         ? std::string::npos
                                                         : plus - start);
        TKey key;
        if (!FindKey(name, key))
            return false;
        keys.push_back(key);
        if (plus == std::string::npos)
            break;
        start = plus + 1;
    }
    size_t i;
    for (i = 0; i < keys.size(); ++i)
        g_steps.push_back(KeyStep(TStep::KEY_DOWN, keys[i]));
    for (i = keys.size(); i-- > 0;)
        g_steps.push_back(KeyStep(TStep::KEY_UP, keys[i]));
    return true;
}

// Text typed on a US keyboard: capitals with Shift.
bool AddText(const std::string& text)
{
    TKey shift;
    FindKey("shift", shift);
    for (size_t i = 0; i < text.size(); ++i) {
        char c = text[i];
        const bool capital = c >= 'A' && c <= 'Z';
        if (capital)
            c = static_cast<char>(c - 'A' + 'a');
        TKey key;
        if (c == ' ') {
            FindKey("space", key);
        } else if (c == '-') {
            FindKey("minus", key);
        } else if (c == '.') {
            FindKey("period", key);
        } else if (!FindKey(std::string(1, c), key)) {
            return false;
        }
        if (capital)
            g_steps.push_back(KeyStep(TStep::KEY_DOWN, shift));
        g_steps.push_back(KeyStep(TStep::KEY_DOWN, key));
        g_steps.push_back(KeyStep(TStep::KEY_UP, key));
        if (capital)
            g_steps.push_back(KeyStep(TStep::KEY_UP, shift));
    }
    return true;
}

// The pointer commands: click, press and release take X Y and then any of
// right, shift, ctrl, alt and "hold MS"; move takes X Y.
bool AddPointerCommand(const TWords& words)
{
    i32 x;
    i32 y;
    if (words.size() < WORD_POINTER_OPTIONS || !ParseNumber(words[WORD_POINTER_X], x)
        || !ParseNumber(words[WORD_POINTER_Y], y))
        return false;
    const std::string& command = words[WORD_COMMAND];
    i32 button = TStep::LEFT_BUTTON;
    u32 hold = 0;
    std::vector<TKey> modifiers;
    for (size_t at = WORD_POINTER_OPTIONS; at < words.size(); ++at) {
        TKey key;
        i32 span;
        if (words[at] == "right") {
            button = TStep::RIGHT_BUTTON;
        } else if (words[at] == "left") {
            button = TStep::LEFT_BUTTON;
        } else if (words[at] == "middle") {
            button = TStep::MIDDLE_BUTTON;
        } else if (words[at] == "hold" && at + 1 < words.size()
                   && ParseNumber(words[at + 1], span) && span >= 0) {
            hold = static_cast<u32>(span);
            ++at;
        } else if ((words[at] == "shift" || words[at] == "ctrl"
                    || words[at] == "alt") && FindKey(words[at], key)) {
            modifiers.push_back(key);
        } else {
            return false;
        }
    }
    if (command == "move" && (button || hold || !modifiers.empty()))
        return false;
    size_t i;
    if (command != "release") {
        for (i = 0; i < modifiers.size(); ++i)
            g_steps.push_back(KeyStep(TStep::KEY_DOWN, modifiers[i]));
    }
    g_steps.push_back(PointerStep(TStep::MOVE, x, y, button));
    if (command == "click" || command == "press")
        g_steps.push_back(PointerStep(TStep::BUTTON_DOWN, x, y, button));
    if (hold)
        g_steps.push_back(HoldStep(hold));
    if (command == "click" || command == "release")
        g_steps.push_back(PointerStep(TStep::BUTTON_UP, x, y, button));
    if (command != "press") {
        for (i = modifiers.size(); i-- > 0;)
            g_steps.push_back(KeyStep(TStep::KEY_UP, modifiers[i]));
    }
    return true;
}

// A key as the window of a player with a US keyboard brings it. With Ctrl
// held it types the character it has without Shift.
void DeliverKey(const TKey& key, bool down)
{
    platform::InputEvent event = {};
    event.kind = down ? platform::inputKeyDown : platform::inputKeyUp;
    event.key = key.key;
    if (down) {
        const bool shifted = platform::isModifierDown(platform::modifierShift)
            && !platform::isModifierDown(platform::modifierControl);
        event.typed = static_cast<u8>(shifted ? key.typedWithShift : key.typed);
    }
    platform::giveInput(event);
}

platform::InputKind PointerInput(const TStep& step)
{
    switch (step.kind) {
    case TStep::BUTTON_DOWN:
        if (step.button == TStep::LEFT_BUTTON)
            return platform::inputLeftDown;
        return step.button == TStep::RIGHT_BUTTON ? platform::inputRightDown
                                                  : platform::inputMiddleDown;
    case TStep::BUTTON_UP:
        if (step.button == TStep::LEFT_BUTTON)
            return platform::inputLeftUp;
        return step.button == TStep::RIGHT_BUTTON ? platform::inputRightUp
                                                  : platform::inputMiddleUp;
    case TStep::WHEEL:
        return platform::inputWheel;
    default:
        return platform::inputPointerMove;
    }
}

// When a button is let go the pointer moves once more to where it is, and
// the game works out again what lies there, which the click may have
// changed.
void DeliverPointer(const TStep& step)
{
    platform::InputEvent event = {};
    event.kind = PointerInput(step);
    event.x = step.x;
    event.y = step.y;
    if (step.kind == TStep::WHEEL)
        event.notches = step.button;
    platform::giveInput(event);
    if (step.kind != TStep::BUTTON_UP)
        return;
    // Only with the HD folder: the references of the suite "unchanged" come
    // from a build whose driver does not send it.
    if (gHDOptions.active || step.button == TStep::MIDDLE_BUTTON) {
        event.kind = platform::inputPointerMove;
        platform::giveInput(event);
    }
}

void Deliver(const TStep& step)
{
    switch (step.kind) {
    case TStep::KEY_DOWN:
    case TStep::KEY_UP:
        DeliverKey(step.key, step.kind == TStep::KEY_DOWN);
        break;
    case TStep::MOVE:
    case TStep::BUTTON_DOWN:
    case TStep::BUTTON_UP:
    case TStep::WHEEL:
        DeliverPointer(step);
        break;
    case TStep::SETUP: {
        const TWords words = g_setup;
        if (!TestSetup(words))
            Fail(EXIT_SCRIPT_ERROR, "setup %s failed", words[WORD_KIND].c_str());
        break;
    }
    case TStep::HOLD:
        break;
    }
    // The game is busy with the event, not idle.
    g_lastIdle = kNever;
}

void StartWait(EWait wait, u32 span, u32 timeout)
{
    g_wait = wait;
    g_waitStart = g_now;
    g_waitSpan = span;
    g_waitTimeout = timeout;
}

// "timeout MS" at the end of a wait.
bool ParseTimeout(const TWords& words, size_t at, u32& timeout)
{
    timeout = kDefaultTimeout;
    if (words.size() == at)
        return true;
    i32 value;
    if (words.size() != at + TIMEOUT_WORDS || words[at] != "timeout"
        || !ParseNumber(words[at + 1], value) || value <= 0)
        return false;
    timeout = static_cast<u32>(value);
    return true;
}

// Run one line, or with run false only check it. Returns false for a
// line the driver does not understand.
bool Execute(const TWords& words, bool run)
{
    const std::string& command = words[WORD_COMMAND];
    i32 value;
    u32 timeout;
    if (command == "wait") {
        if (words.size() < WORDS_WITH_ARGUMENT)
            return false;
        if (words[WORD_KIND] == "window") {
            if (words.size() < WORD_WAIT_TIMEOUT
                || !ParseTimeout(words, WORD_WAIT_TIMEOUT, timeout))
                return false;
            if (run) {
                g_waitName = words[WORD_WAIT_VALUE];
                StartWait(WAIT_WINDOW, kNoSpan, timeout);
            }
            return true;
        }
        if (words[WORD_KIND] == "idle") {
            size_t at = WORD_WAIT_VALUE;
            value = kDefaultIdle;
            if (words.size() > WORD_WAIT_VALUE && words[WORD_WAIT_VALUE] != "timeout") {
                if (!ParseNumber(words[WORD_WAIT_VALUE], value) || value < 0)
                    return false;
                at = WORD_WAIT_TIMEOUT;
            }
            if (!ParseTimeout(words, at, timeout))
                return false;
            if (run)
                StartWait(WAIT_IDLE, static_cast<u32>(value),
                          timeout + static_cast<u32>(value));
            return true;
        }
        if (words[WORD_KIND] == "time") {
            if (words.size() != WORD_WAIT_TIMEOUT
                || !ParseNumber(words[WORD_WAIT_VALUE], value) || value < 0)
                return false;
            if (run)
                StartWait(WAIT_TIME, static_cast<u32>(value), kNoTimeout);
            return true;
        }
        return false;
    }
    if (command == "key") {
        if (words.size() < WORDS_WITH_ARGUMENT)
            return false;
        for (size_t i = WORD_ARGUMENT; i < words.size(); ++i) {
            if (!AddKeyChord(words[i]))
                return false;
        }
        return true;
    }
    if (command == "keydown" || command == "keyup") {
        TKey key;
        if (words.size() != WORDS_WITH_ARGUMENT || !FindKey(words[WORD_ARGUMENT], key))
            return false;
        g_steps.push_back(KeyStep(
            command == "keydown" ? TStep::KEY_DOWN : TStep::KEY_UP, key));
        return true;
    }
    if (command == "type") {
        std::string text;
        for (size_t i = WORD_ARGUMENT; i < words.size(); ++i) {
            if (i > WORD_ARGUMENT)
                text += ' ';
            text += words[i];
        }
        return !text.empty() && AddText(text);
    }
    if (command == "move" || command == "click" || command == "press"
        || command == "release")
        return AddPointerCommand(words);
    if (command == "wheel") {
        i32 x;
        i32 y;
        if (words.size() != WHEEL_WORDS || !ParseNumber(words[WORD_POINTER_X], x)
            || !ParseNumber(words[WORD_POINTER_Y], y)
            || !ParseNumber(words[WORD_WHEEL_NOTCHES], value))
            return false;
        g_steps.push_back(PointerStep(TStep::MOVE, x, y));
        // One event for each notch.
        for (i32 notch = abs(value); notch > 0; --notch)
            g_steps.push_back(PointerStep(TStep::WHEEL, x, y,
                value > 0 ? TStep::AWAY_FROM_USER : TStep::TOWARDS_USER));
        return true;
    }
    if (command == "setup") {
        if (!TestSetupIsKnown(words))
            return false;
        g_setup = words;
        g_steps.push_back(PointerStep(TStep::SETUP, 0, 0));
        return true;
    }
    if (command == "dump") {
        // dump frame NAME [mask X Y W H]...: rectangles that change from
        // run to run, such as the time a file was saved, are blacked out.
        // "layout-mask" counts from the corner of the 800 x 600 layout in
        // the middle of a larger screen, where the game's own windows
        // stand, so one line fits every screen size.
        std::vector<RECT> masks;
        size_t at = WORD_DUMP_MASKS;
        while (words.size() >= WORD_DUMP_MASKS && words[WORD_KIND] == "frame"
               && at + MASK_WORDS <= words.size()
               && (words[at] == "mask" || words[at] == "layout-mask")) {
            i32 box[BOX_NUMBERS];
            for (i32 i = 0; i < BOX_NUMBERS; ++i) {
                if (!ParseNumber(words[at + 1 + i], box[i]))
                    return false;
            }
            if (words[at] == "layout-mask" && gpWindowManager
                && gpWindowManager->screenBitmap) {
                box[BOX_X] += (gpWindowManager->screenBitmap->GetWidth() - LAYOUT_WIDTH) / 2;
                box[BOX_Y] += (gpWindowManager->screenBitmap->GetHeight() - LAYOUT_HEIGHT) / 2;
            }
            const RECT mask = {box[BOX_X], box[BOX_Y], box[BOX_X] + box[BOX_WIDTH],
                               box[BOX_Y] + box[BOX_HEIGHT]};
            masks.push_back(mask);
            at += MASK_WORDS;
        }
        if (words.size() < WORD_DUMP_MASKS || at != words.size()
            || (words[WORD_KIND] != "frame" && words[WORD_KIND] != "windows"
                && words[WORD_KIND] != "screen"))
            return false;
        if (!run)
            return true;
        if (words[WORD_KIND] == "frame") {
            if (!WriteScreen(OutputPath(words[WORD_DUMP_NAME] + ".bmp"), masks))
                Fail(EXIT_SCRIPT_ERROR, "cannot write the screen to %s.bmp",
                     words[WORD_DUMP_NAME].c_str());
            Log("frame %s (%s on top)", words[WORD_DUMP_NAME].c_str(),
                TopWindowName().c_str());
            return true;
        }
        if (words[WORD_KIND] == "windows") {
            if (!WriteWindows(OutputPath(words[WORD_DUMP_NAME] + ".txt")))
                Fail(EXIT_SCRIPT_ERROR, "cannot write %s.txt",
                     words[WORD_DUMP_NAME].c_str());
            Log("windows %s", words[WORD_DUMP_NAME].c_str());
            return true;
        }
        // dump screen NAME: what the window shows, after the picture was
        // scaled to its size.
        Fail(EXIT_SCRIPT_ERROR, "no picture of the display %s: what the window shows"
             " cannot be read back", words[WORD_DUMP_NAME].c_str());
    }
    if (command == "assert") {
        // assert absent|present X Y W H RRGGBB: no pixel, or at least
        // one, of the rectangle has the colour.
        i32 box[BOX_NUMBERS];
        if (words.size() != ASSERT_WORDS
            || (words[WORD_KIND] != "absent" && words[WORD_KIND] != "present"))
            return false;
        for (i32 i = 0; i < BOX_NUMBERS; ++i) {
            if (!ParseNumber(words[WORD_ASSERT_BOX + i], box[i]))
                return false;
        }
        char* end = NULL;
        const u32 colour = static_cast<u32>(
            strtoul(words[WORD_ASSERT_COLOUR].c_str(), &end, 16));
        if (words[WORD_ASSERT_COLOUR].size() != kColourDigits || *end != '\0'
            || box[BOX_WIDTH] <= 0 || box[BOX_HEIGHT] <= 0)
            return false;
        if (!run)
            return true;
        i32 firstX = 0;
        i32 firstY = 0;
        const i32 found = CountColour(box[BOX_X], box[BOX_Y], box[BOX_WIDTH],
                                      box[BOX_HEIGHT], colour, firstX, firstY);
        if (found == kNoScreen)
            Fail(EXIT_SCRIPT_ERROR, "no screen to look at");
        if ((words[WORD_KIND] == "absent") == (found == 0)) {
            Log("assert %s %s: passed", words[WORD_KIND].c_str(),
                words[WORD_ASSERT_COLOUR].c_str());
        } else {
            ++g_failedAssertions;
            Log("line %d: assertion failed: %d pixels of %s in %d,%d"
                " %dx%d, the first at %d,%d", g_currentLine, found,
                words[WORD_ASSERT_COLOUR].c_str(), box[BOX_X], box[BOX_Y],
                box[BOX_WIDTH], box[BOX_HEIGHT], firstX, firstY);
        }
        return true;
    }
    if (command == "seed") {
        if (words.size() != WORDS_WITH_ARGUMENT
            || !ParseNumber(words[WORD_ARGUMENT], value))
            return false;
        if (run) {
            SRand(value);
            Log("seed %d", value);
        }
        return true;
    }
    if (command == "map-seed") {
        if (words.size() != WORDS_WITH_ARGUMENT
            || !ParseNumber(words[WORD_ARGUMENT], value))
            return false;
        if (run) {
            g_mapSeed = value;
            Log("map-seed %d", value);
        }
        return true;
    }
    if (command == "log") {
        std::string text;
        for (size_t i = WORD_ARGUMENT; i < words.size(); ++i) {
            text += ' ';
            text += words[i];
        }
        if (run)
            Log("log%s", text.c_str());
        return true;
    }
    if (command == "quit") {
        value = EXIT_PASSED;
        if (words.size() > WORDS_WITH_ARGUMENT
            || (words.size() == WORDS_WITH_ARGUMENT
                && !ParseNumber(words[WORD_ARGUMENT], value)))
            return false;
        if ((g_failedAssertions || g_faults) && value == EXIT_PASSED)
            value = EXIT_ASSERTION_FAILED;
        if (run)
            Quit(value, "quit");
        return true;
    }
    return false;
}

// Whether the condition of the current wait holds at this request for
// input. A wait that runs out fails the script.
bool WaitIsOver()
{
    switch (g_wait) {
    case WAIT_NOTHING:
        return true;
    case WAIT_DELIVERY:
        return false;
    case WAIT_TAKEN:
        return true;
    case WAIT_WINDOW:
        if (TopWindowName() == g_waitName) {
            Log("window %s", g_waitName.c_str());
            return true;
        }
        break;
    case WAIT_IDLE:
        if (g_now - g_idleSince >= g_waitSpan) {
            Log("idle %u", g_waitSpan);
            return true;
        }
        break;
    case WAIT_TIME:
        return g_now - g_waitStart >= g_waitSpan;
    }
    if (g_now - g_waitStart > g_waitTimeout) {
        if (g_wait == WAIT_WINDOW)
            Fail(EXIT_TIMEOUT, "no %s on top after %u ms; %s is",
                 g_waitName.c_str(), g_waitTimeout, TopWindowName().c_str());
        Fail(EXIT_TIMEOUT, "the game was not idle for %u ms within %u ms",
             g_waitSpan, g_waitTimeout);
    }
    return false;
}

void Run()
{
    for (;;) {
        if (!WaitIsOver())
            return;
        g_wait = WAIT_NOTHING;
        if (g_nextStep < g_steps.size()) {
            const TStep& step = g_steps[g_nextStep];
            if (step.kind == TStep::HOLD) {
                ++g_nextStep;
                StartWait(WAIT_TIME, step.span, kNoTimeout);
            } else {
                StartWait(WAIT_DELIVERY, kNoSpan, kNoTimeout);
            }
            continue;
        }
        g_steps.clear();
        g_nextStep = 0;
        if (g_nextLine >= g_lines.size()) {
            Quit(g_failedAssertions || g_faults ? EXIT_ASSERTION_FAILED : EXIT_PASSED,
                 "end of script");
        }
        g_currentLine = g_lineNumbers[g_nextLine];
        const TWords& words = g_lines[g_nextLine++];
        if (!Execute(words, true))
            Fail(EXIT_SCRIPT_ERROR, "cannot run \"%s\"", words[WORD_COMMAND].c_str());
    }
}

void SplitWords(const char* text, TWords& words)
{
    words.clear();
    std::string word;
    for (const char* at = text;; ++at) {
        const char c = *at;
        if (c == '\0' || c == '#' || c == ' ' || c == '\t' || c == '\r'
            || c == '\n') {
            if (!word.empty())
                words.push_back(word);
            word.erase();
            if (c == '\0' || c == '#')
                return;
        } else {
            word += c;
        }
    }
}

bool LoadScript(const char* path)
{
    FILE* file = fopen(path, "r");
    if (!file)
        return false;
    char text[kLongestScriptLine];
    i32 number = 0;
    TWords words;
    while (fgets(text, sizeof(text), file)) {
        ++number;
        SplitWords(text, words);
        if (words.empty())
            continue;
        g_lines.push_back(words);
        g_lineNumbers.push_back(number);
    }
    fclose(file);
    return true;
}

void Start()
{
    // Folders and files of the system, not of the game.
    const char* path = getenv("HOMM3_TEST_SCRIPT");
    if (!path || !*path) {
        g_state = DRIVER_OFF;
        return;
    }
    g_state = DRIVER_ON;
    platform::shutOutInput();
    const char* folder = getenv("HOMM3_TEST_OUTPUT");
    if (folder && *folder) {
        g_outputFolder = folder;
        if (g_outputFolder.back() != '/')
            g_outputFolder += '/';
    }
    g_log = fopen(OutputPath("driver.log").c_str(), "w");
    if (!LoadScript(path))
        Fail(EXIT_SCRIPT_ERROR, "cannot read the script %s", path);
    // Reject a script with a mistake before the game starts.
    for (size_t line = 0; line < g_lines.size(); ++line) {
        g_currentLine = g_lineNumbers[line];
        if (!Execute(g_lines[line], false))
            Fail(EXIT_SCRIPT_ERROR, "cannot run \"%s\"",
                 g_lines[line][WORD_COMMAND].c_str());
        g_steps.clear();
    }
    g_currentLine = kNoLine;
    Log("script %s, %u lines", path, static_cast<u32>(g_lines.size()));
    // Sleeps, movies and sounds keep the platform's own clock, which counts
    // the same way only with a replay (docs/porting.md).
    if (!getenv("HOMM3_INPUT_REPLAY"))
        Log("HOMM3_INPUT_REPLAY is not set: the run does not repeat exactly");
}

} // namespace

bool TestDriverActive()
{
    if (g_state == DRIVER_UNREAD)
        Start();
    return g_state == DRIVER_ON;
}

u32 TestDriverTime()
{
    // A loop that watches the clock without pumping messages still sees
    // it move.
    if (platform::onWindowThread() && ++g_readsSinceFrame >= kReadsPerTick) {
        g_readsSinceFrame = 0;
        ++g_now;
        if (!g_clockWarned) {
            g_clockWarned = true;
            Log("the clock moved on without the message pump");
        }
    }
    return g_now;
}

void TestDriverFrame()
{
    if (!TestDriverActive())
        return;
    ++g_frames;
    ++g_now;
    g_readsSinceFrame = 0;
    if (g_wait == WAIT_DELIVERY && g_nextStep < g_steps.size()) {
        // Taken before delivery: a setup can start a nested loop that pumps
        // messages again.
        g_wait = WAIT_TAKEN;
        const TStep step = g_steps[g_nextStep++];
        Deliver(step);
    }
}

void TestDriverInputIdle()
{
    if (!TestDriverActive() || g_running)
        return;
    if (g_lastIdle == kNever || g_now - g_lastIdle > kIdleGap)
        g_idleSince = g_now;
    g_lastIdle = g_now;
    g_running = true;
    Run();
    g_running = false;
}

i32 TestDriverMapSeed()
{
    return g_mapSeed;
}

void TestDriverFault(const char* what, const char* detail)
{
    if (!TestDriverActive())
        return;
    ++g_faults;
    Log("fault: %s\n%s", what, detail);
}
