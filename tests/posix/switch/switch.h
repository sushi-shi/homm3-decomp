// The parts of libnx that src/Platform/Switch/Controls.cpp and Profile.cpp
// use, with devices and users that the tests controls.cpp and profile.cpp set.
#ifndef HOMM3_TEST_SWITCH_H
#define HOMM3_TEST_SWITCH_H

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <string>

#include "fixed_ints.h"

typedef std::uint64_t u64;
typedef std::uint32_t u32;
typedef std::int32_t s32;
typedef u32 Result;

#define R_FAILED(result) ((result) != 0)
#define R_SUCCEEDED(result) ((result) == 0)
#define JOYSTICK_MAX 0x7fff

enum : u64 {
    HidNpadButton_A = 1 << 0,
    HidNpadButton_B = 1 << 1,
    HidNpadButton_X = 1 << 2,
    HidNpadButton_Y = 1 << 3,
    HidNpadButton_StickL = 1 << 4,
    HidNpadButton_StickR = 1 << 5,
    HidNpadButton_L = 1 << 6,
    HidNpadButton_R = 1 << 7,
    HidNpadButton_ZL = 1 << 8,
    HidNpadButton_ZR = 1 << 9,
    HidNpadButton_Plus = 1 << 10,
    HidNpadButton_Minus = 1 << 11,
    HidNpadButton_Left = 1 << 12,
    HidNpadButton_Up = 1 << 13,
    HidNpadButton_Right = 1 << 14,
    HidNpadButton_Down = 1 << 15
};
enum { HidNpadStyleSet_NpadStandard = 0x1f };

struct HidAnalogStickState {
    s32 x = 0;
    s32 y = 0;
};
struct HidTouchState {
    u32 x = 0;
    u32 y = 0;
};
struct HidTouchScreenState {
    s32 count = 0;
    HidTouchState touches[16];
};
struct PadState {
    u64 buttons_cur = 0;
    u64 buttons_old = 0;
};
struct SwkbdConfig {};

struct FakeDevices {
    u64 nanoseconds = 0;
    u64 buttons = 0;
    HidAnalogStickState sticks[2];
    HidTouchScreenState touch;
    // The software keyboard: what it opened with, what is typed in it, and
    // what else happens before it closes.
    std::string initial;
    std::string typed;
    bool cancelled = false;
    void (*whileOpen)() = nullptr;
};
extern FakeDevices g_devices;

inline void padConfigureInput(i32, i32) {}
inline void padInitializeDefault(PadState* pad) { *pad = PadState(); }
inline void padUpdate(PadState* pad)
{
    pad->buttons_old = pad->buttons_cur;
    pad->buttons_cur = g_devices.buttons;
}
inline u64 padGetButtons(const PadState* pad) { return pad->buttons_cur; }
inline u64 padGetButtonsDown(const PadState* pad) { return pad->buttons_cur & ~pad->buttons_old; }
inline u64 padGetButtonsUp(const PadState* pad) { return pad->buttons_old & ~pad->buttons_cur; }
inline HidAnalogStickState padGetStickPos(const PadState*, i32 stick) { return g_devices.sticks[stick]; }

inline void hidInitializeTouchScreen() {}
inline std::size_t hidGetTouchScreenStates(HidTouchScreenState* states, std::size_t)
{
    *states = g_devices.touch;
    return 1;
}

inline u64 armGetSystemTick() { return g_devices.nanoseconds; }
inline u64 armTicksToNs(u64 ticks) { return ticks; }

inline Result swkbdCreate(SwkbdConfig*, i32) { return 0; }
inline void swkbdConfigMakePresetDefault(SwkbdConfig*) {}
inline void swkbdConfigSetStringLenMax(SwkbdConfig*, u32) {}
inline void swkbdConfigSetReturnButtonFlag(SwkbdConfig*, u32) {}
inline void swkbdConfigSetInitialText(SwkbdConfig*, const char* text) { g_devices.initial = text; }
inline void swkbdConfigSetInitialCursorPos(SwkbdConfig*, u32) {}
inline Result swkbdShow(SwkbdConfig*, char* text, std::size_t size)
{
    std::strncpy(text, g_devices.typed.c_str(), size - 1);
    if (g_devices.whileOpen)
        g_devices.whileOpen();
    return g_devices.cancelled ? 1 : 0;
}
inline void swkbdClose(SwkbdConfig*) {}

#define ACC_USER_LIST_SIZE 8
enum AccountServiceType { AccountServiceType_Application = 0 };
struct AccountUid {
    u64 uid[2];
};
struct AccountProfile {};
struct AccountUserData {};
struct AccountProfileBase {
    AccountUid uid;
    u64 lastEditTimestamp;
    char nickname[0x20];
};
struct PselUserSelectionSettings {
    AccountUid invalid_uid_list[ACC_USER_LIST_SIZE];
};

struct FakeUsers {
    // Before the start the console asked for this one, or nobody.
    AccountUid preselected = {};
    s32 count = 0;
    AccountUid all[ACC_USER_LIST_SIZE] = {};
    // In the system's window; nobody closes it.
    AccountUid chosen = {};
    i32 asked = 0;
    std::string nickname;
    bool works = true;
    i32 open = 0;  // services and profiles
};
extern FakeUsers g_users;

inline Result accountInitialize(AccountServiceType)
{
    g_users.open += g_users.works;
    return g_users.works ? 0 : 1;
}
inline void accountExit() { --g_users.open; }
inline bool accountUidIsValid(const AccountUid* user) { return user->uid[0] != 0 || user->uid[1] != 0; }
inline Result accountGetPreselectedUser(AccountUid* user)
{
    *user = g_users.preselected;
    return accountUidIsValid(user) ? 0 : 1;
}
inline Result accountListAllUsers(AccountUid* users, s32 most, s32* count)
{
    *count = g_users.count < most ? g_users.count : most;
    for (s32 i = 0; i < *count; ++i)
        users[i] = g_users.all[i];
    return 0;
}
inline Result accountGetProfile(AccountProfile*, AccountUid)
{
    ++g_users.open;
    return 0;
}
inline Result accountProfileGet(AccountProfile*, AccountUserData*, AccountProfileBase* base)
{
    std::memcpy(base->nickname, g_users.nickname.data(),
                g_users.nickname.size() < sizeof(base->nickname) ? g_users.nickname.size() : sizeof(base->nickname));
    return 0;
}
inline void accountProfileClose(AccountProfile*) { --g_users.open; }
inline Result pselShowUserSelector(AccountUid* user, const PselUserSelectionSettings*)
{
    ++g_users.asked;
    *user = g_users.chosen;
    return accountUidIsValid(user) ? 0 : 1;
}

#endif
