#ifndef HOMM3_INPUTMGR_H
#define HOMM3_INPUTMGR_H

#include "basemgr.h"
#include "platform.h"
#include "message.h"

// Keyboard scan codes as message::codeX carries them (low byte for plain keys,
// the second byte for extended keys - textntry's numpad row and smackmgr's
// video-abort filter read them).
enum EKeyCodes {
    // The three keys textEntryWidget::IgnoreKey swallows before its
    // OnKeyPress ever sees them; its dec/sub/sub switch descent fixes
    // the values 1, 15 and 28 exactly.
    KEYCODE_ESCAPE = 0x01,
    KEYCODE_TAB = 0x0f,
    KEYCODE_ENTER = 0x1c,
    KEYCODE_A = 0x1e,
    KEYCODE_C = 0x2e,
    // Button hotkeys: button::set_hotkey takes a key message's m_codeX, and
    // the windows give their buttons the standard set-1 code of the letter
    // on the button (adventure map, combat bar, campaign plates).
    KEYCODE_Q = 0x10,
    KEYCODE_W = 0x11,
    KEYCODE_E = 0x12,
    KEYCODE_R = 0x13,
    KEYCODE_U = 0x16,
    KEYCODE_O = 0x18,
    KEYCODE_H = 0x23,
    KEYCODE_K = 0x25,
    KEYCODE_Z = 0x2c,
    KEYCODE_M = 0x32,
    // Each value is read straight off that table (the index is codeX - 1)
    // and the arm behind it confirms the letter: T next town, I scenario
    // info, P puzzle map, S save, D dig, L load, V view world, N new
    // game, SPACE trigger the cell under the hero.
    KEYCODE_T = 0x14,
    KEYCODE_I = 0x17,
    KEYCODE_P = 0x19,
    KEYCODE_S = 0x1f,
    KEYCODE_D = 0x20,
    KEYCODE_F = 0x21,
    KEYCODE_L = 0x26,
    KEYCODE_V = 0x2f,
    KEYCODE_N = 0x31,
    KEYCODE_SPACE = 0x39,
    // The function-key band AsciiConvert singles out.
    KEYCODE_F1 = 0x3b,
    KEYCODE_F2 = 0x3c,
    KEYCODE_F3 = 0x3d,
    KEYCODE_F4 = 0x3e,
    KEYCODE_F5 = 0x3f,
    KEYCODE_F6 = 0x40,
    KEYCODE_F7 = 0x41,
    KEYCODE_F8 = 0x42,
    KEYCODE_F10 = 0x44,
    KEYCODE_KP_7 = 0x47,
    KEYCODE_KP_8 = 0x48,
    KEYCODE_KP_9 = 0x49,
    // Combat-log scroll-up. The adjacent numpad table fixes the value.
    KEYCODE_KP_MINUS = 0x4a,
    KEYCODE_KP_4 = 0x4b,
    KEYCODE_KP_5 = 0x4c,
    KEYCODE_KP_6 = 0x4d,
    KEYCODE_KP_1 = 0x4f,
    KEYCODE_KP_2 = 0x50,
    KEYCODE_KP_3 = 0x51,
    KEYCODE_KP_0 = 0x52,
    // The level-up dialog picks its left skill with the 1 key (scan
    // code 2) and its right skill with KEYCODE_2 (TLevelUpWindow's handler).
    KEYCODE_1 = 0x02,
    // The filename-charset rows CSaveGameEdit::IgnoreKey dispatches.
    // They are the standard set-1 codes for the digit and punctuation
    // keys whose (shifted) characters are illegal in DOS filenames.
    KEYCODE_2 = 0x03,
    KEYCODE_5 = 0x06,
    KEYCODE_8 = 0x09,
    KEYCODE_SEMICOLON = 0x27,
    KEYCODE_APOSTROPHE = 0x28,
    KEYCODE_GRAVE = 0x29,
    KEYCODE_BACKSLASH = 0x2b,
    KEYCODE_COMMA = 0x33,
    KEYCODE_PERIOD = 0x34,
    // The two SHIFT keys: hero::windowHandler re-evaluates its rollover
    // when either is pressed or released.
    KEYCODE_LEFT_SHIFT = 0x2a,
    KEYCODE_RIGHT_SHIFT = 0x36,
    KEYCODE_SLASH = 0x35,
    // The numpad Del/decimal key, one past KP_0 - the caret editor's
    // forward-delete arm.
    KEYCODE_KP_DECIMAL = 0x53,
    // Filed in this enum because codeX is the carrier for both domains
    // and every other consumer of the ASCII half compares character
    // literals.
    KEYCODE_ASCII_BACKSPACE = 0x7f,
    KEYCODE_F11 = 0x57,
    KEYCODE_F12 = 0x58
};

// GetEvent returns the message BY VALUE.
class inputManager : public baseManager {
public:
    // The message constructor supplies Complete's zeroed records.
    message iBuffer[64];
    int iHead;
    int iTail;
    int bufferBusy;
    int mouseInstalled;
    // The 0x848..0x947 span is unchanged.
    short scanCodeTable[128];
    int keyboardInstalled;
    int keyboardFilter;
    int keyCodeType;
    int extendFlag;
    void MakeScanCodeTable();
    void AsciiConvert(message* msg);
    int currWidgetID;
    int prevDialog;

    inputManager();

    virtual int Open(int kFilter);
    virtual void Close();
    virtual int Main(message& msg);
    void Flush();
    message GetEvent();
    message PeekEvent();
    void SetMouseCoords(int x, int y);
    int GetCurrQuals();
    void SetKeyCodeType(int newType);
    void ForceMouseMove();
};

extern inputManager* gpInputManager;

// The Windows-message bridges (inputmgr.cpp bodies; kbwin's
// AppWndProc forwards the keyboard/mouse arms through them).
int KeyboardMessageHandler(void* hwnd, unsigned winMsg, unsigned wParam, long lParam);
int MouseMessageHandler(void* hwnd, unsigned winMsg, unsigned wParam, long lParam);

#endif
