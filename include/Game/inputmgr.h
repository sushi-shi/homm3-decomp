#ifndef HOMM3_INPUTMGR_H
#define HOMM3_INPUTMGR_H

#include "fixed_ints.h"
#include "basemgr.h"
#include "platform.h"
#include "message.h"

// The bits of GetKeyState's answer: a key that locks is switched on, and
// the key is held down.
enum EKeyState {
    KEY_STATE_TOGGLED = 0x1,
    KEY_STATE_DOWN = 0x8000
};

// Whether a key or a mouse button (VK_*) is held down, by the messages
// read so far.
inline bool KeyHeld(i32 key)
{
    return (GetKeyState(key) & KEY_STATE_DOWN) != 0;
}
// KeyboardMessageHandler copies the low byte of the Windows scan code
// into codeX. AsciiConvert replaces it with a character or an extended
// code when the input manager switches to text entry.
enum EKeyCodes {
    // No key: a button without a hotkey.
    KEYCODE_NONE = 0,
    // IgnoreKey filters Escape, Tab and Enter before text entry.
    KEYCODE_ESCAPE = 0x01,
    KEYCODE_BACKSPACE = 0x0e,
    KEYCODE_TAB = 0x0f,
    KEYCODE_ENTER = 0x1c,
    KEYCODE_A = 0x1e,
    KEYCODE_B = 0x30,
    KEYCODE_C = 0x2e,
    KEYCODE_Q = 0x10,
    KEYCODE_W = 0x11,
    KEYCODE_E = 0x12,
    KEYCODE_R = 0x13,
    KEYCODE_U = 0x16,
    KEYCODE_O = 0x18,
    KEYCODE_H = 0x23,
    KEYCODE_G = 0x22,
    KEYCODE_K = 0x25,
    KEYCODE_Z = 0x2c,
    KEYCODE_M = 0x32,
    KEYCODE_T = 0x14,
    KEYCODE_I = 0x17,
    KEYCODE_P = 0x19,
    KEYCODE_S = 0x1f,
    KEYCODE_D = 0x20,
    // Cast the current Faerie Dragon spell.
    KEYCODE_F = 0x21,
    KEYCODE_L = 0x26,
    KEYCODE_V = 0x2f,
    KEYCODE_N = 0x31,
    KEYCODE_SPACE = 0x39,
    KEYCODE_F1 = 0x3b,
    KEYCODE_F2 = 0x3c,
    KEYCODE_F3 = 0x3d,
    KEYCODE_F4 = 0x3e,
    KEYCODE_F5 = 0x3f,
    KEYCODE_F6 = 0x40,
    KEYCODE_F7 = 0x41,
    KEYCODE_F8 = 0x42,
    KEYCODE_F10 = 0x44,
    // Keyboard navigation. Windows uses the scan codes shared with the
    // number pad.
    KEYCODE_HOME = 0x47,
    KEYCODE_UP = 0x48,
    KEYCODE_PAGE_UP = 0x49,
    KEYCODE_LEFT = 0x4b,
    KEYCODE_RIGHT = 0x4d,
    KEYCODE_END = 0x4f,
    KEYCODE_DOWN = 0x50,
    KEYCODE_PAGE_DOWN = 0x51,
    KEYCODE_INSERT = 0x52,
    KEYCODE_DELETE = 0x53,

    // GetCharPressed reads the high byte for keypad digits.
    KEYCODE_KP_7 = 0x47,
    KEYCODE_KP_8 = 0x48,
    KEYCODE_KP_9 = 0x49,
    KEYCODE_KP_4 = 0x4b,
    KEYCODE_KP_5 = 0x4c,
    KEYCODE_KP_6 = 0x4d,
    KEYCODE_KP_1 = 0x4f,
    KEYCODE_KP_2 = 0x50,
    KEYCODE_KP_3 = 0x51,
    KEYCODE_KP_0 = 0x52,
    KEYCODE_1 = 0x02,
    KEYCODE_2 = 0x03,
    KEYCODE_4 = 0x05,
    // CSaveGameEdit checks the shifted number row.
    KEYCODE_NUMBER_ROW_2 = 0x03,
    KEYCODE_5 = 0x06,
    KEYCODE_8 = 0x09,
    KEYCODE_0 = 0x0b,
    KEYCODE_SEMICOLON = 0x27,
    KEYCODE_APOSTROPHE = 0x28,
    KEYCODE_GRAVE = 0x29,
    KEYCODE_BACKSLASH = 0x2b,
    KEYCODE_COMMA = 0x33,
    KEYCODE_PERIOD = 0x34,
    KEYCODE_MINUS = 0x0c,
    KEYCODE_EQUALS = 0x0d,
    KEYCODE_LEFT_BRACKET = 0x1a,
    KEYCODE_RIGHT_BRACKET = 0x1b,
    KEYCODE_F9 = 0x43,
    // The signs of the number pad.
    KEYCODE_KP_MINUS = 0x4a,
    KEYCODE_KP_PLUS = 0x4e,
    // The two SHIFT keys: THeroScreenWindow::WindowHandler re-evaluates its rollover
    // when either is pressed or released.
    KEYCODE_LEFT_SHIFT = 0x2a,
    KEYCODE_RIGHT_SHIFT = 0x36,
    // Both Ctrl keys and both Alt keys share a scan code.
    KEYCODE_CONTROL = 0x1d,
    KEYCODE_ALT = 0x38,
    KEYCODE_CAPS_LOCK = 0x3a,
    KEYCODE_SLASH = 0x35,
    // MakeScanCodeTable maps Backspace (scan code 14) to ASCII DEL.
    // After AsciiConvert, textEntryWidget::OnKeyPress uses that byte to
    // delete the character to the left of the caret.
    KEYCODE_ASCII_DEL = 0x7f,
    KEYCODE_F11 = 0x57,
    KEYCODE_F12 = 0x58
};

// The Windows queue holds 64 messages of 32 bytes each.
class inputManager HOMM3_FINAL : public baseManager {
public:
    enum { MAX_NUM_MESSAGES = 64, SCAN_CODE_COUNT = 128 };

    message iBuffer[MAX_NUM_MESSAGES];
    i32 iHead;
    i32 iTail;
    i32 bufferBusy;
    i32 mouseInstalled;
    // Function keys need the high byte. Ordinary keys use the low byte.
    i16 scanCodeTable[SCAN_CODE_COUNT];
    i32 keyboardInstalled;
    i32 keyboardFilter;
    i32 keyCodeType;
    i32 extendFlag;
    void MakeScanCodeTable();
    void AsciiConvert(message& msg);
    i32 currWidgetID;
    heroWindow* prevDialog;

    inputManager();

    virtual i32 Open(i32 kFilter);
    virtual void Close();
    virtual i32 Main(message& msg);
    void Flush();
    message GetEvent();
    message PeekEvent();
    void SetMouseCoords(i32 x, i32 y);
    i32 GetCurrQuals();
    void SetKeyCodeType(i32 newType);
    void ForceMouseMove();
    // Queue a message; the oldest one is dropped when the queue is full.
    void Push(i32 msgId, i32 codeX, i32 codeY, i32 mouseX, i32 mouseY);
};

extern inputManager* gpInputManager;

// The HD adventure map can be dragged with the right or middle button
// held (UI.AdvMgr.DragMap). The adventure manager arms a drag at the
// press; once the pointer is more than POINTER_DRAG_THRESHOLD pixels from
// the press point on either axis, a right-click popup the press opened
// closes as if the button had been released. A release disarms it.
enum { POINTER_DRAG_THRESHOLD = 23 };
void ArmPointerDrag(i32 x, i32 y);

// What the handlers below answer the window procedure: a message they took
// goes no further, any other one is passed on.
enum EInputHandlerResult {
    INPUT_MESSAGE_TAKEN = 0,
    INPUT_MESSAGE_PASSED_ON = 1
};

// AppWndProc forwards keyboard and mouse events to these handlers.
i32 KeyboardMessageHandler(HWND hwnd, UINT winMsg, WPARAM wParam, LPARAM lParam);
i32 MouseMessageHandler(HWND hwnd, UINT winMsg, WPARAM wParam, LPARAM lParam);
// The middle button and the wheel (HD data folder only), at a game pixel.
i32 HDMouseMessageHandler(u32 winMsg, u32 wParam, i32 x, i32 y);
// The keyboard of the HD edition (Alt and F10 as keys, arrow and number
// pad scan codes, the game's key list); may rewrite the scan code in
// lParam.
i32 HDKeyboardMessageHandler(u32 winMsg, u32 wParam, LPARAM& lParam);
// Queue a key press and release.
void HDPushKeyPress(i32 scanCode);
// UI.CapsAsEnter: start at the main menu; the window procedure reports
// activation.
void HDStartCapsAsEnter();
void HDGameWindowActivated(bool active);

#endif
