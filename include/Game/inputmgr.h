#ifndef HOMM3_INPUTMGR_H
#define HOMM3_INPUTMGR_H

#include "basemgr.h"
#include "platform.h"
#include "message.h"

// Keyboard scan codes as message::codeX carries them (low byte for
// plain keys, the second byte for extended keys - textntry's numpad
// row and smackmgr's video-abort filter read them). NH3API
// interface/key_codes.hpp EKeyCodes spellings; only the byte-proven
// consumers' values are listed - grow the roster as consumers land.
// Mac CChatEdit::OnKeyPress at 0x212248 proves Enter, Escape and F1..F8's
// native values through its key dispatch and literal recipient arms. Other
// rows currently retain their Windows values until a Mac consumer proves them.
enum EKeyCodes {
    // The three keys textEntryWidget::IgnoreKey (0x5bba20) swallows
    // before its OnKeyPress ever sees them; its dec/sub/sub switch
    // descent fixes the values 1, 15 and 28 exactly.
    KEYCODE_ESCAPE = H3_NATIVE_KEY_CODE(0x01, 0x35),
    KEYCODE_TAB = 0x0f,
    KEYCODE_ENTER = H3_NATIVE_KEY_CODE(0x1c, 0x24),
    KEYCODE_A = 0x1e,
    KEYCODE_C = 0x2e,
    // Button hotkeys: button::set_hotkey takes a key message's codeX, and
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
    // The nine letter/space rows advManager::ProcessKeyPress's byte-index
    // table names. Each value is read straight off that table (the index
    // is codeX - 1) and the arm behind it confirms the letter: T next
    // town, I scenario info, P puzzle map, S save, D dig, L load, V view
    // world, N new game, SPACE trigger the cell under the hero.
    KEYCODE_T = 0x14,
    KEYCODE_I = 0x17,
    KEYCODE_P = 0x19,
    KEYCODE_S = 0x1f,
    KEYCODE_D = 0x20,
    // ProcessCombatMsg's Complete-only Faerie Dragon spell shortcut.
    // The retail key jump table fixes the standard set-1 F scan code.
    KEYCODE_F = 0x21,
    KEYCODE_L = 0x26,
    KEYCODE_V = 0x2f,
    KEYCODE_N = 0x31,
    KEYCODE_SPACE = 0x39,
    // The function-key band AsciiConvert singles out: F1..F10 are the
    // contiguous 0x3b..0x44 run, F11/F12 sit apart at 0x57/0x58 - all
    // four bounds byte-proven by its scan-table branch.
    KEYCODE_F1 = H3_NATIVE_KEY_CODE(0x3b, 0x7a),
    KEYCODE_F2 = H3_NATIVE_KEY_CODE(0x3c, 0x78),
    KEYCODE_F3 = H3_NATIVE_KEY_CODE(0x3d, 0x63),
    KEYCODE_F4 = H3_NATIVE_KEY_CODE(0x3e, 0x76),
    KEYCODE_F5 = H3_NATIVE_KEY_CODE(0x3f, 0x60),
    KEYCODE_F6 = H3_NATIVE_KEY_CODE(0x40, 0x61),
    KEYCODE_F7 = H3_NATIVE_KEY_CODE(0x41, 0x62),
    KEYCODE_F8 = H3_NATIVE_KEY_CODE(0x42, 0x64),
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
    // The filename-charset rows CSaveGameEdit::IgnoreKey (0x57cfe0)
    // dispatches: its 0x53-entry byte-index table files exactly these
    // scan codes into its reject / shift-reject arms, fixing each
    // value. They are the standard set-1 codes for the digit and
    // punctuation keys whose (shifted) characters are illegal in DOS
    // filenames.
    KEYCODE_2 = 0x03,
    KEYCODE_5 = 0x06,
    KEYCODE_8 = 0x09,
    KEYCODE_SEMICOLON = 0x27,
    KEYCODE_APOSTROPHE = 0x28,
    KEYCODE_GRAVE = 0x29,
    KEYCODE_BACKSLASH = 0x2b,
    KEYCODE_COMMA = 0x33,
    KEYCODE_PERIOD = 0x34,
    // The two SHIFT keys: THeroScreenWindow::WindowHandler re-evaluates its rollover
    // when either is pressed or released.
    KEYCODE_LEFT_SHIFT = 0x2a,
    KEYCODE_RIGHT_SHIFT = 0x36,
    // CSaveGameEdit::IgnoreKey's Mac table entry 0x2c selects its ignore arm.
    KEYCODE_SLASH = H3_NATIVE_KEY_CODE(0x35, 0x2c),
    // The numpad Del/decimal key, one past KP_0 - the caret editor's
    // forward-delete arm. Its value is forced by the same dense jump
    // table that fixes KP_1/KP_4/KP_6/KP_7: textEntryWidget::OnKeyPress
    // 0x5bac50 indexes msg->codeX over 0x47..0x53 and files this case
    // at the table's last slot.
    KEYCODE_KP_DECIMAL = 0x53,
    // Not a scan code: the value inputManager::AsciiConvert 0x4ec6f0
    // leaves in msg->codeX for the backspace key, which is the only
    // reason a consumer ever sees it. textEntryWidget::OnKeyPress tests
    // for it immediately after the AsciiConvert call and takes its
    // delete-left arm. Filed in this enum because codeX is the carrier
    // for both domains and every other consumer of the ASCII half
    // compares character literals.
    KEYCODE_ASCII_BACKSPACE = 0x7f,
    KEYCODE_F11 = 0x57,
    KEYCODE_F12 = 0x58
};

// Dreamcast roster with the 40->32-byte message shift: iBuffer@0x38
// (64 messages), iHead@0x838, iTail@0x83c, bufferBusy@0x840,
// mouseInstalled@0x844, scanCodeTable@0x848, keyboardInstalled@0x948,
// keyboardFilter@0x94c, keyCodeType@0x950, extendFlag@0x954,
// currWidgetID@0x958, prevDialog@0x95c (tail past that unmodeled).
// GetEvent returns the message BY VALUE (retail body 0x4ec590).
class inputManager : public baseManager {
public:
    enum { MAX_NUM_MESSAGES = 64 };

    // DC inputManager type 0x240a declares iBuffer as message[64].
    // The canonical message constructor supplies Complete's zeroed records.
    message iBuffer[MAX_NUM_MESSAGES];
    int iHead;
    int iTail;
    int bufferBusy;
    int mouseInstalled;
    // 128 SHORTS, not 256 bytes: AsciiConvert indexes it
    // `[ecx + 2*codeX + 0x848]` and reads the function-key band with
    // `movsx ...word ptr`, everything else with the low byte only.
    // The 0x848..0x947 span is unchanged.
    short scanCodeTable[128];
    int keyboardInstalled;
    int keyboardFilter;
    int keyCodeType;
    int extendFlag;
    void MakeScanCodeTable();
    void AsciiConvert(message& msg);
    int currWidgetID;
    heroWindow* prevDialog;

    inputManager();

    virtual int Open(int kFilter);        // slot 0, 0x4ec4d0
    virtual void Close();                 // slot 1, 0x4ec540
    virtual int Main(message& msg);       // slot 2, 0x4ec560
    void Flush();
    message GetEvent();
    message PeekEvent();
    // Dreamcast declares SetMouseCoords here and never calls it; no native image has
    // a body.
    void SetMouseCoords(int x, int y);
    int GetCurrQuals();
    void SetKeyCodeType(int newType);
    void ForceMouseMove();
};

DATA(0x006994e0) extern inputManager* gpInputManager;

// The Windows-message bridges (inputmgr.cpp bodies; kbwin's
// AppWndProc forwards the keyboard/mouse arms through them).
int KeyboardMessageHandler(void* hwnd, unsigned winMsg, unsigned wParam, long lParam);  // 0x4ec0e0
int MouseMessageHandler(void* hwnd, unsigned winMsg, unsigned wParam, long lParam);     // 0x4ec290

#endif  /* HOMM3_INPUTMGR_H */
