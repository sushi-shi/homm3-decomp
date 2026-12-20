#ifndef HOMM3_INPUTMGR_H
#define HOMM3_INPUTMGR_H

#include "basemgr.h"
#include "platform.h"
#include "message.h"

// KeyboardMessageHandler copies the low byte of the Windows scan code
// into codeX. AsciiConvert replaces it with a character or an extended
// code when the input manager switches to text entry.
//
// The Mac uses 0x1000 plus the uppercase character for letter hotkeys.
// See the main menu at 0x11c718, the map and combat buttons at 0xd1c
// and 0x77818, and the dispatches at 0x928c and 0x83be0.
//
// Evidence: No native record names the key codes. The type, the KEYCODE_
// prefix and the names NH3API key_codes.hpp also has are NH3API's.
enum EKeyCodes {
    // IgnoreKey filters Escape, Tab and Enter before text entry.
    // The Mac tests 0x35, 0x30 and 0x24 at 0x1b0798.
    KEYCODE_ESCAPE = H3_NATIVE_KEY_CODE(0x01, 0x35),
    KEYCODE_TAB = H3_NATIVE_KEY_CODE(0x0f, 0x30),
    KEYCODE_ENTER = H3_NATIVE_KEY_CODE(0x1c, 0x24),
    KEYCODE_A = H3_NATIVE_KEY_CODE(0x1e, 0x1041),
    KEYCODE_B = H3_NATIVE_KEY_CODE(0x30, 0x1042),
    KEYCODE_C = H3_NATIVE_KEY_CODE(0x2e, 0x1043),
    KEYCODE_Q = H3_NATIVE_KEY_CODE(0x10, 0x1051),
    KEYCODE_W = H3_NATIVE_KEY_CODE(0x11, 0x1057),
    KEYCODE_E = H3_NATIVE_KEY_CODE(0x12, 0x1045),
    KEYCODE_R = H3_NATIVE_KEY_CODE(0x13, 0x1052),
    KEYCODE_U = H3_NATIVE_KEY_CODE(0x16, 0x1055),
    KEYCODE_O = H3_NATIVE_KEY_CODE(0x18, 0x104f),
    KEYCODE_H = H3_NATIVE_KEY_CODE(0x23, 0x1048),
    KEYCODE_K = H3_NATIVE_KEY_CODE(0x25, 0x104b),
    KEYCODE_Z = H3_NATIVE_KEY_CODE(0x2c, 0x105a),
    KEYCODE_M = H3_NATIVE_KEY_CODE(0x32, 0x104d),
    KEYCODE_T = H3_NATIVE_KEY_CODE(0x14, 0x1054),
    KEYCODE_I = H3_NATIVE_KEY_CODE(0x17, 0x1049),
    KEYCODE_P = H3_NATIVE_KEY_CODE(0x19, 0x1050),
    KEYCODE_S = H3_NATIVE_KEY_CODE(0x1f, 0x1053),
    KEYCODE_D = H3_NATIVE_KEY_CODE(0x20, 0x1044),
    // Cast the current Faerie Dragon spell.
    KEYCODE_F = H3_NATIVE_KEY_CODE(0x21, 0x1046),
    KEYCODE_L = H3_NATIVE_KEY_CODE(0x26, 0x104c),
    KEYCODE_V = H3_NATIVE_KEY_CODE(0x2f, 0x1056),
    KEYCODE_N = H3_NATIVE_KEY_CODE(0x31, 0x104e),
    KEYCODE_SPACE = H3_NATIVE_KEY_CODE(0x39, 0x31),
    // Mac chat maps F1 through F8 to the eight recipients at 0x212248.
    KEYCODE_F1 = H3_NATIVE_KEY_CODE(0x3b, 0x7a),
    KEYCODE_F2 = H3_NATIVE_KEY_CODE(0x3c, 0x78),
    KEYCODE_F3 = H3_NATIVE_KEY_CODE(0x3d, 0x63),
    KEYCODE_F4 = H3_NATIVE_KEY_CODE(0x3e, 0x76),
    KEYCODE_F5 = H3_NATIVE_KEY_CODE(0x3f, 0x60),
    KEYCODE_F6 = H3_NATIVE_KEY_CODE(0x40, 0x61),
    KEYCODE_F7 = H3_NATIVE_KEY_CODE(0x41, 0x62),
    KEYCODE_F8 = H3_NATIVE_KEY_CODE(0x42, 0x64),
    KEYCODE_F10 = 0x44,
    // Keyboard navigation. Windows uses the scan codes shared with the
    // number pad. The Mac distinguishes page and cursor keys.
    //
    // Mac OnKeyPress at 0x1afbf0, overview at 0x13b204 and the
    // slider table at section 1 + 0x4f398 identify these actions.
    KEYCODE_HOME = H3_NATIVE_KEY_CODE(0x47, 0x73),
    KEYCODE_UP = H3_NATIVE_KEY_CODE(0x48, 0x7e),
    KEYCODE_PAGE_UP = H3_NATIVE_KEY_CODE(0x49, 0x74),
    KEYCODE_LEFT = H3_NATIVE_KEY_CODE(0x4b, 0x7b),
    KEYCODE_RIGHT = H3_NATIVE_KEY_CODE(0x4d, 0x7c),
    KEYCODE_END = H3_NATIVE_KEY_CODE(0x4f, 0x77),
    KEYCODE_DOWN = H3_NATIVE_KEY_CODE(0x50, 0x7d),
    KEYCODE_PAGE_DOWN = H3_NATIVE_KEY_CODE(0x51, 0x79),
    KEYCODE_DELETE = H3_NATIVE_KEY_CODE(0x53, 0x75),

    // GetCharPressed reads the high byte for keypad digits. The Mac
    // retains the same table at section 1 + 0x53b70.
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
    // Level-up choices and world map zoom use the Mac keypad
    // (0x11af34..40 and 0x208568, 0x208634, 0x208700).
    KEYCODE_1 = H3_NATIVE_KEY_CODE(0x02, 0x53),
    KEYCODE_2 = H3_NATIVE_KEY_CODE(0x03, 0x54),
    KEYCODE_4 = H3_NATIVE_KEY_CODE(0x05, 0x56),
    // CSaveGameEdit checks the shifted number row. The three Mac
    // entries in the table at 0x4f044 dispatch to the same test at 0x186bcc.
    KEYCODE_NUMBER_ROW_2 = H3_NATIVE_KEY_CODE(0x03, 0x13),
    KEYCODE_5 = H3_NATIVE_KEY_CODE(0x06, 0x17),
    KEYCODE_8 = H3_NATIVE_KEY_CODE(0x09, 0x1c),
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
    // MakeScanCodeTable maps Backspace (scan code 14) to ASCII DEL.
    // After AsciiConvert, textEntryWidget::OnKeyPress uses that byte to
    // delete the character to the left of the caret.
    KEYCODE_ASCII_DEL = 0x7f,
    KEYCODE_F11 = 0x57,
    KEYCODE_F12 = 0x58
};

// The Windows queue holds 64 messages of 32 bytes each. Dreamcast's
// message record has two additional coordinates.
class inputManager : public baseManager {
public:
    enum { MAX_NUM_MESSAGES = 64, SCAN_CODE_COUNT = 128 };

    message iBuffer[MAX_NUM_MESSAGES];
    int iHead;
    int iTail;
    int bufferBusy;
    int mouseInstalled;
    // Function keys need the high byte. Ordinary keys use the low byte.
    short scanCodeTable[SCAN_CODE_COUNT];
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
    // Dreamcast declares SetMouseCoords. No body is known.
    void SetMouseCoords(int x, int y);
    int GetCurrQuals();
    void SetKeyCodeType(int newType);
    void ForceMouseMove();
};

DATA(0x006994e0) extern inputManager* gpInputManager;

// AppWndProc forwards keyboard and mouse events to these handlers.
int KeyboardMessageHandler(HWND hwnd, unsigned winMsg, unsigned wParam, long lParam);  // 0x4ec0e0
int MouseMessageHandler(HWND hwnd, unsigned winMsg, unsigned wParam, long lParam);     // 0x4ec290

#endif  /* HOMM3_INPUTMGR_H */
