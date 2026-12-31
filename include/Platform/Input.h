#ifndef HOMM3_PLATFORM_INPUT_H
#define HOMM3_PLATFORM_INPUT_H

#include "fixed_ints.h"
#include "Call.h"

// What the player and the window system do to the game, in the order they
// did it. kbwin.cpp takes the events one at a time:
//
//     Process1WindowsMessage         AppEvent
//       nextInput    ------------->    one event
//       waitForInput ------------->    one event, while minimized
namespace platform {

// The keys, by their place on a US keyboard. The numbers are the scan codes
// of a PC's keyboard, which the game's own key codes (EKeyCodes) and its
// tables for typed text use. The keypad has the numbers of the cursor keys,
// and the two Ctrl, Alt, Enter and slash keys have one number each.
enum Key {
    keyEscape = 0x01,
    key1 = 0x02,
    key2 = 0x03,
    key3 = 0x04,
    key4 = 0x05,
    key5 = 0x06,
    key6 = 0x07,
    key7 = 0x08,
    key8 = 0x09,
    key9 = 0x0a,
    key0 = 0x0b,
    keyMinus = 0x0c,
    keyEquals = 0x0d,
    keyBackspace = 0x0e,
    keyTab = 0x0f,
    keyQ = 0x10,
    keyW = 0x11,
    keyE = 0x12,
    keyR = 0x13,
    keyT = 0x14,
    keyY = 0x15,
    keyU = 0x16,
    keyI = 0x17,
    keyO = 0x18,
    keyP = 0x19,
    keyLeftBracket = 0x1a,
    keyRightBracket = 0x1b,
    keyEnter = 0x1c,
    keyControl = 0x1d,
    keyA = 0x1e,
    keyS = 0x1f,
    keyD = 0x20,
    keyF = 0x21,
    keyG = 0x22,
    keyH = 0x23,
    keyJ = 0x24,
    keyK = 0x25,
    keyL = 0x26,
    keySemicolon = 0x27,
    keyApostrophe = 0x28,
    keyGrave = 0x29,
    keyLeftShift = 0x2a,
    keyBackslash = 0x2b,
    keyZ = 0x2c,
    keyX = 0x2d,
    keyC = 0x2e,
    keyV = 0x2f,
    keyB = 0x30,
    keyN = 0x31,
    keyM = 0x32,
    keyComma = 0x33,
    keyPeriod = 0x34,
    keySlash = 0x35,
    keyRightShift = 0x36,
    keyKeypadMultiply = 0x37,
    keyAlt = 0x38,
    keySpace = 0x39,
    keyCapsLock = 0x3a,
    keyF1 = 0x3b,
    keyF2 = 0x3c,
    keyF3 = 0x3d,
    keyF4 = 0x3e,
    keyF5 = 0x3f,
    keyF6 = 0x40,
    keyF7 = 0x41,
    keyF8 = 0x42,
    keyF9 = 0x43,
    keyF10 = 0x44,
    keyNumLock = 0x45,
    keyScrollLock = 0x46,
    keyHome = 0x47,
    keyUp = 0x48,
    keyPageUp = 0x49,
    keyKeypadMinus = 0x4a,
    keyLeft = 0x4b,
    keyKeypad5 = 0x4c,
    keyRight = 0x4d,
    keyKeypadPlus = 0x4e,
    keyEnd = 0x4f,
    keyDown = 0x50,
    keyPageDown = 0x51,
    keyInsert = 0x52,
    keyDelete = 0x53,
    // The key between the left Shift and Z that a US keyboard lacks.
    keyExtraBackslash = 0x56,
    keyF11 = 0x57,
    keyF12 = 0x58
};

enum InputKind {
    inputKeyDown,       // key, typed; again and again while the key is held
    inputKeyUp,         // key
    inputPointerMove,   // x, y
    inputLeftDown,      // x, y; the second press of a double click as well
    inputLeftUp,        // x, y
    inputRightDown,     // x, y
    inputRightUp,       // x, y
    inputMiddleDown,    // x, y
    inputMiddleUp,      // x, y
    inputWheel,         // x, y, notches
    inputText,          // typed; from an input method (followInputMethod)
    inputFocusGained,   // the window has the keyboard
    inputFocusLost,
    inputMenuCommand,   // command; no system draws the menu yet (Window.h)
    inputClose          // the player closes the window
};

struct InputEvent {
    InputKind kind;
    Key key;
    // The character the key types in the player's own keyboard layout, in
    // Unicode (Keyboard.h), or 0. The game then reads its scan code tables.
    u32 typed;
    // On the game's screen.
    i32 x;
    i32 y;
    // Turns of the wheel, away from the player above 0. Finer steps are
    // added up to whole ones.
    i32 notches;
    i32 command;
    // The second press of the left button at one place within half a second.
    bool doubleClick;
};

// Takes the next event; false when there is none. The screen is then
// presented, and the clock and the game's other threads move on.
bool PLATFORM_CALL nextInput(InputEvent& event);
// Takes the next event, waiting until there is one.
void PLATFORM_CALL waitForInput(InputEvent& event);

// The keys that change what others do. Both keys of a pair count as one, and
// it is down or up as the last of the two was moved.
enum Modifier { modifierShift, modifierControl, modifierAlt };
bool PLATFORM_CALL isModifierDown(Modifier modifier);

// Whether one key or button is held, by the events taken so far.
bool PLATFORM_CALL isKeyDown(Key key);
enum Button { buttonLeft, buttonRight, buttonMiddle };
bool PLATFORM_CALL isButtonDown(Button button);

// What the last press of a key wrote if it was a digit or the point of the
// keypad with Num Lock on, or 0. The game knows these keys by the numbers of
// the cursor keys beside them.
char PLATFORM_CALL keypadCharacter(Key key);

// For the game's test driver (testdriver.cpp): the event comes next after
// those that wait, as if the player had done it. From the first one on, or
// from shutOutInput on, the window's own input no longer reaches the game.
void PLATFORM_CALL giveInput(const InputEvent& event);
void PLATFORM_CALL shutOutInput();

struct ScreenPoint {
    i32 x;
    i32 y;
};

// The pointer's place on the game's screen.
ScreenPoint PLATFORM_CALL pointerPosition();

// While the player writes a text, the system's input method may take the
// keys for a word that it composes, and bring the word's characters as
// inputText. It shows the word at the place on the game's screen.
void PLATFORM_CALL followInputMethod(bool on, ScreenPoint place);

}

#endif
