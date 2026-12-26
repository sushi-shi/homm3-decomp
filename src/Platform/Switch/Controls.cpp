#include "Controls.h"

#include "../Hosted/Controls.h"
#include "../Hosted/Window.h"

#include <switch.h>

#include <algorithm>
#include <string>

namespace platform::console {
namespace {

PadState g_pad;

struct ButtonPair {
    u64 console;
    u32 button;
};
const ButtonPair kButtons[] = {
    { HidNpadButton_A, controls::buttonUse },
    { HidNpadButton_B, controls::buttonBack },
    { HidNpadButton_X, controls::buttonTop },
    { HidNpadButton_Y, controls::buttonSide },
    { HidNpadButton_L, controls::buttonL },
    { HidNpadButton_R, controls::buttonR },
    { HidNpadButton_ZL, controls::buttonZL },
    { HidNpadButton_ZR, controls::buttonZR },
    { HidNpadButton_Plus, controls::buttonStart },
    { HidNpadButton_Minus, controls::buttonSelect },
    { HidNpadButton_StickL, controls::buttonStickL },
    { HidNpadButton_StickR, controls::buttonStickR },
    { HidNpadButton_Left, controls::buttonLeft },
    { HidNpadButton_Up, controls::buttonUp },
    { HidNpadButton_Right, controls::buttonRight },
    { HidNpadButton_Down, controls::buttonDown },
};

controls::Stick stick(i32 number)
{
    const HidAnalogStickState state = padGetStickPos(&g_pad, number);
    return { static_cast<float>(state.x) / JOYSTICK_MAX, static_cast<float>(-state.y) / JOYSTICK_MAX };
}

// The panel counts 1280 x 720 whatever is drawn; the game's screen stands
// in its middle, 1.2 times as large:
//
//     0    160              1120  1280
//     +-----+------------------+-----+
//     |     |     800 x 600    |     |
//     +-----+------------------+-----+
//
// Margins that fill the display (window::margin) leave 1.6 pixels on each side.
const float kTouchScale = 720.0f / window::kHeight;

controls::Point touched(const HidTouchState& touch)
{
    const float left = (1280.0f - window::width() * kTouchScale) / 2.0f;
    return { (static_cast<float>(touch.x) - left) / kTouchScale,
             static_cast<float>(touch.y) / kTouchScale };
}

// The next character of UTF-8 text, which the system wrote and is whole.
std::uint32_t nextCharacter(const char*& text)
{
    u8 first = static_cast<u8>(*text++);
    i32 more = first >= 0xf0 ? 3 : first >= 0xe0 ? 2 : first >= 0xc0 ? 1 : 0;
    std::uint32_t character = more == 0 ? first : first & (0x3fu >> more);
    while (more-- > 0 && *text)
        character = (character << 6) | (static_cast<u8>(*text++) & 0x3f);
    return character;
}

void appendUtf8(std::string& text, std::uint32_t character)
{
    if (character < 0x80) {
        text += static_cast<char>(character);
        return;
    }
    i32 more = character < 0x800 ? 1 : character < 0x10000 ? 2 : 3;
    static const i32 kFirst[] = { 0, 0xc0, 0xe0, 0xf0 };
    text += static_cast<char>(kFirst[more] | (character >> (6 * more)));
    while (more-- > 0)
        text += static_cast<char>(0x80 | ((character >> (6 * more)) & 0x3f));
}

}

void startControls()
{
    padConfigureInput(1, HidNpadStyleSet_NpadStandard);
    padInitializeDefault(&g_pad);
    hidInitializeTouchScreen();
    controls::start();
}

void pollControls(i32 pointerX, i32 pointerY, const GiveInput& give)
{
    controls::poll(pointerX, pointerY, give);
}

}

platform::controls::Devices platform::controls::readDevices()
{
    using namespace console;
    Devices devices;
    devices.time = armTicksToNs(armGetSystemTick());
    padUpdate(&g_pad);
    const u64 held = padGetButtons(&g_pad);
    for (const ButtonPair& pair : kButtons) {
        if (held & pair.console)
            devices.buttons |= pair.button;
    }
    devices.left = stick(0);
    devices.right = stick(1);
    HidTouchScreenState screen = {};
    if (hidGetTouchScreenStates(&screen, 1)) {
        devices.fingers = std::clamp(static_cast<i32>(screen.count), 0, 2);
        for (i32 i = 0; i < devices.fingers; ++i)
            devices.finger[i] = touched(screen.touches[i]);
    }
    return devices;
}

bool platform::console::editText(std::u32string& text, i32 longest)
{
    SwkbdConfig keyboard;
    if (R_FAILED(swkbdCreate(&keyboard, 0)))
        return false;
    std::string old;
    for (char32_t character : text)
        appendUtf8(old, character);
    // The system's keyboard writes 500 characters at most.
    longest = std::clamp(longest, 1, 500);
    swkbdConfigMakePresetDefault(&keyboard);
    swkbdConfigSetStringLenMax(&keyboard, static_cast<u32>(longest));
    swkbdConfigSetReturnButtonFlag(&keyboard, 0);
    swkbdConfigSetInitialText(&keyboard, old.c_str());
    swkbdConfigSetInitialCursorPos(&keyboard, 1);  // behind the text
    std::string edited(static_cast<std::size_t>(longest) * 4 + 1, '\0');
    bool done = R_SUCCEEDED(swkbdShow(&keyboard, edited.data(), edited.size()));
    swkbdClose(&keyboard);
    controls::comeBackFromKeyboard();
    if (!done)
        return false;
    text.clear();
    for (const char* at = edited.c_str(); *at;)
        text += static_cast<char32_t>(nextCharacter(at));
    return true;
}
