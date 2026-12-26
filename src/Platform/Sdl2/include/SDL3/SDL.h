// The part of SDL3 the port uses, for builds that have only SDL2: the
// Nintendo Switch, until devkitPro's SDL3 is released (docs/switch.md).
// C++17, platform only.
//
// This folder stands on the include path in SDL3's place, so the sources
// of src/Platform/Sdl3 are the same in both builds. Sdl.cpp carries the
// calls out through SDL2. Names, values and results are SDL3's; an SDL3
// call that is missing here does not compile. To go back to SDL3, delete
// src/Platform/Sdl2 and the option HOMM3_SDL2.
#ifndef HOMM3_PLATFORM_SDL3_ON_SDL2_H
#define HOMM3_PLATFORM_SDL3_ON_SDL2_H

#include <cmath>
#include <cstdint>

#include "fixed_ints.h"

// The names are SDL2's too. In a namespace they are other symbols for the
// linker, and Sdl.cpp, which needs both, does not open it.
namespace sdl3on2 {

using Uint8 = std::uint8_t;
using Uint16 = std::uint16_t;
using Uint32 = std::uint32_t;
using Uint64 = std::uint64_t;

// The library in use, for the log.
const i32 SDL_MAJOR_VERSION = 2;
extern const i32 SDL_MINOR_VERSION;
extern const i32 SDL_MICRO_VERSION;

const Uint32 SDL_INIT_AUDIO = 0x10;
const Uint32 SDL_INIT_VIDEO = 0x20;
const Uint32 SDL_INIT_EVENTS = 0x4000;
bool SDL_Init(Uint32 flags);
bool SDL_InitSubSystem(Uint32 flags);
void SDL_QuitSubSystem(Uint32 flags);
void SDL_Quit();
const char* SDL_GetError();
Uint64 SDL_GetTicksNS();
i32 SDL_strcasecmp(const char* one, const char* other);
inline float SDL_floorf(float value) { return std::floor(value); }

inline constexpr char SDL_HINT_AUDIO_DEVICE_SAMPLE_FRAMES[] = "SDL_AUDIO_DEVICE_SAMPLE_FRAMES";
bool SDL_SetHint(const char* name, const char* value);

const Uint32 SDL_MESSAGEBOX_ERROR = 0x10;
struct SDL_Window;
bool SDL_ShowSimpleMessageBox(Uint32 flags, const char* title, const char* message,
                              SDL_Window* window);

// --- Keys -------------------------------------------------------------------

// The numbers of the USB keyboard page, in SDL2 and SDL3 alike.
enum SDL_Scancode {
    SDL_SCANCODE_UNKNOWN = 0, SDL_SCANCODE_A = 4, SDL_SCANCODE_Z = 29, SDL_SCANCODE_1 = 30,
    SDL_SCANCODE_0 = 39, SDL_SCANCODE_RETURN = 40, SDL_SCANCODE_ESCAPE = 41,
    SDL_SCANCODE_BACKSPACE = 42, SDL_SCANCODE_TAB = 43, SDL_SCANCODE_SPACE = 44,
    SDL_SCANCODE_MINUS = 45, SDL_SCANCODE_EQUALS = 46, SDL_SCANCODE_LEFTBRACKET = 47,
    SDL_SCANCODE_RIGHTBRACKET = 48, SDL_SCANCODE_BACKSLASH = 49, SDL_SCANCODE_SEMICOLON = 51,
    SDL_SCANCODE_APOSTROPHE = 52, SDL_SCANCODE_GRAVE = 53, SDL_SCANCODE_COMMA = 54,
    SDL_SCANCODE_PERIOD = 55, SDL_SCANCODE_SLASH = 56, SDL_SCANCODE_CAPSLOCK = 57,
    SDL_SCANCODE_F1 = 58, SDL_SCANCODE_F2 = 59, SDL_SCANCODE_F3 = 60, SDL_SCANCODE_F4 = 61,
    SDL_SCANCODE_F5 = 62, SDL_SCANCODE_F6 = 63, SDL_SCANCODE_F7 = 64, SDL_SCANCODE_F8 = 65,
    SDL_SCANCODE_F9 = 66, SDL_SCANCODE_F10 = 67, SDL_SCANCODE_F11 = 68, SDL_SCANCODE_F12 = 69,
    SDL_SCANCODE_SCROLLLOCK = 71, SDL_SCANCODE_INSERT = 73, SDL_SCANCODE_HOME = 74,
    SDL_SCANCODE_PAGEUP = 75, SDL_SCANCODE_DELETE = 76, SDL_SCANCODE_END = 77,
    SDL_SCANCODE_PAGEDOWN = 78, SDL_SCANCODE_RIGHT = 79, SDL_SCANCODE_LEFT = 80,
    SDL_SCANCODE_DOWN = 81, SDL_SCANCODE_UP = 82, SDL_SCANCODE_NUMLOCKCLEAR = 83,
    SDL_SCANCODE_KP_DIVIDE = 84, SDL_SCANCODE_KP_MULTIPLY = 85, SDL_SCANCODE_KP_MINUS = 86,
    SDL_SCANCODE_KP_PLUS = 87, SDL_SCANCODE_KP_ENTER = 88, SDL_SCANCODE_KP_1 = 89,
    SDL_SCANCODE_KP_2 = 90, SDL_SCANCODE_KP_3 = 91, SDL_SCANCODE_KP_4 = 92,
    SDL_SCANCODE_KP_5 = 93, SDL_SCANCODE_KP_6 = 94, SDL_SCANCODE_KP_7 = 95,
    SDL_SCANCODE_KP_8 = 96, SDL_SCANCODE_KP_9 = 97, SDL_SCANCODE_KP_0 = 98,
    SDL_SCANCODE_KP_PERIOD = 99, SDL_SCANCODE_NONUSBACKSLASH = 100, SDL_SCANCODE_LCTRL = 224,
    SDL_SCANCODE_LSHIFT = 225, SDL_SCANCODE_LALT = 226, SDL_SCANCODE_RCTRL = 228,
    SDL_SCANCODE_RSHIFT = 229, SDL_SCANCODE_RALT = 230, SDL_SCANCODE_COUNT = 512,
};

using SDL_Keycode = Uint32;
using SDL_Keymod = Uint16;
const SDL_Keycode SDLK_EXTENDED_MASK = 1u << 29;
const SDL_Keycode SDLK_SCANCODE_MASK = 1u << 30;
const SDL_Keycode SDLK_UNKNOWN = 0;
const SDL_Keycode SDLK_BACKSPACE = 0x08;
const SDL_Keycode SDLK_TAB = 0x09;
const SDL_Keycode SDLK_RETURN = 0x0d;
const SDL_Keycode SDLK_ESCAPE = 0x1b;
const SDL_Keycode SDLK_DELETE = 0x7f;
const SDL_Keycode SDLK_LEFT_TAB = 0x20000001u;
const SDL_Keymod SDL_KMOD_SHIFT = 0x0003;
const SDL_Keymod SDL_KMOD_CTRL = 0x00c0;
const SDL_Keymod SDL_KMOD_CAPS = 0x2000;
const SDL_Keymod SDL_KMOD_MODE = 0x4000;

const char* SDL_GetScancodeName(SDL_Scancode scancode);
SDL_Scancode SDL_GetScancodeFromName(const char* name);
// SDL2 knows a key's character without modifiers only. Shift and Caps Lock
// are applied as on a US keyboard.
SDL_Keycode SDL_GetKeyFromScancode(SDL_Scancode scancode, SDL_Keymod modifiers, bool keyEvent);

// --- Events -----------------------------------------------------------------

enum SDL_EventType : Uint32 {
    SDL_EVENT_QUIT = 0x100,
    SDL_EVENT_WINDOW_EXPOSED = 0x204,
    SDL_EVENT_WINDOW_RESIZED = 0x206,
    SDL_EVENT_WINDOW_PIXEL_SIZE_CHANGED = 0x207,
    SDL_EVENT_WINDOW_MINIMIZED = 0x209,
    SDL_EVENT_WINDOW_MAXIMIZED = 0x20a,
    SDL_EVENT_WINDOW_RESTORED = 0x20b,
    SDL_EVENT_WINDOW_FOCUS_GAINED = 0x20e,
    SDL_EVENT_WINDOW_FOCUS_LOST = 0x20f,
    SDL_EVENT_WINDOW_CLOSE_REQUESTED = 0x210,
    SDL_EVENT_KEY_DOWN = 0x300,
    SDL_EVENT_KEY_UP = 0x301,
    SDL_EVENT_MOUSE_MOTION = 0x400,
    SDL_EVENT_MOUSE_BUTTON_DOWN = 0x401,
    SDL_EVENT_MOUSE_BUTTON_UP = 0x402,
};

struct SDL_KeyboardEvent {
    SDL_Scancode scancode;
    SDL_Keycode key;
    SDL_Keymod mod;
    bool down;
    bool repeat;
};
struct SDL_MouseMotionEvent {
    float x;
    float y;
};
const Uint8 SDL_BUTTON_LEFT = 1;
const Uint8 SDL_BUTTON_RIGHT = 3;
struct SDL_MouseButtonEvent {
    Uint8 button;
    float x;
    float y;
};
struct SDL_Event {
    Uint32 type;
    union {
        SDL_KeyboardEvent key;
        SDL_MouseMotionEvent motion;
        SDL_MouseButtonEvent button;
    };
};
// The next event of the kinds above; SDL2's others are dropped.
bool SDL_PollEvent(SDL_Event* event);

// --- The window -------------------------------------------------------------

struct SDL_Renderer;
struct SDL_Texture;
struct SDL_Rect {
    i32 x, y, w, h;
};
struct SDL_FRect;
using SDL_DisplayID = Uint32;
using SDL_WindowFlags = Uint64;
const SDL_WindowFlags SDL_WINDOW_FULLSCREEN = 0x1;
const SDL_WindowFlags SDL_WINDOW_RESIZABLE = 0x20;

const char* SDL_GetCurrentVideoDriver();
SDL_DisplayID SDL_GetPrimaryDisplay();
bool SDL_GetDisplayBounds(SDL_DisplayID display, SDL_Rect* bounds);
bool SDL_CreateWindowAndRenderer(const char* title, i32 width, i32 height, SDL_WindowFlags flags,
                                 SDL_Window** window, SDL_Renderer** renderer);
void SDL_DestroyWindow(SDL_Window* window);
bool SDL_SetWindowFullscreen(SDL_Window* window, bool fullscreen);
bool SDL_SetWindowMouseGrab(SDL_Window* window, bool grabbed);
bool SDL_SyncWindow(SDL_Window* window);
bool SDL_RestoreWindow(SDL_Window* window);
bool SDL_RaiseWindow(SDL_Window* window);
bool SDL_ShowCursor();
bool SDL_HideCursor();

enum SDL_RendererLogicalPresentation { SDL_LOGICAL_PRESENTATION_LETTERBOX = 2 };
enum SDL_PixelFormat { SDL_PIXELFORMAT_RGB565 };
enum SDL_TextureAccess { SDL_TEXTUREACCESS_STREAMING };
enum SDL_ScaleMode { SDL_SCALEMODE_NEAREST, SDL_SCALEMODE_PIXELART };
const char* SDL_GetRendererName(SDL_Renderer* renderer);
void SDL_DestroyRenderer(SDL_Renderer* renderer);
bool SDL_GetRenderOutputSize(SDL_Renderer* renderer, i32* width, i32* height);
bool SDL_SetRenderLogicalPresentation(SDL_Renderer* renderer, i32 width, i32 height,
                                      SDL_RendererLogicalPresentation mode);
// SDL2 has already done this when it hands an event over.
bool SDL_ConvertEventToRenderCoordinates(SDL_Renderer* renderer, SDL_Event* event);
SDL_Texture* SDL_CreateTexture(SDL_Renderer* renderer, SDL_PixelFormat format,
                               SDL_TextureAccess access, i32 width, i32 height);
void SDL_DestroyTexture(SDL_Texture* texture);
bool SDL_SetTextureScaleMode(SDL_Texture* texture, SDL_ScaleMode mode);
bool SDL_UpdateTexture(SDL_Texture* texture, const SDL_Rect* part, const void* pixels, i32 pitch);
bool SDL_RenderClear(SDL_Renderer* renderer);
// Shows the whole texture on the whole logical screen.
bool SDL_RenderTexture(SDL_Renderer* renderer, SDL_Texture* texture, const SDL_FRect* from,
                       const SDL_FRect* to);
bool SDL_RenderPresent(SDL_Renderer* renderer);

// --- Sound ------------------------------------------------------------------

#ifndef SDLCALL
#define SDLCALL
#endif
enum SDL_AudioFormat { SDL_AUDIO_S16 };
struct SDL_AudioSpec {
    SDL_AudioFormat format;
    i32 channels;
    i32 freq;
};
struct SDL_AudioStream;
using SDL_AudioDeviceID = Uint32;
const SDL_AudioDeviceID SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK = 0xffffffffu;
using SDL_AudioStreamCallback = void(SDLCALL*)(void* data, SDL_AudioStream* stream, i32 wanted,
                                               i32 total);
const char* SDL_GetCurrentAudioDriver();
SDL_AudioStream* SDL_OpenAudioDeviceStream(SDL_AudioDeviceID device, const SDL_AudioSpec* spec,
                                           SDL_AudioStreamCallback callback, void* data);
bool SDL_ResumeAudioStreamDevice(SDL_AudioStream* stream);
void SDL_DestroyAudioStream(SDL_AudioStream* stream);
// Only the callback puts samples in, for the block it was asked for.
bool SDL_PutAudioStreamData(SDL_AudioStream* stream, const void* samples, i32 bytes);
bool SDL_LockAudioStream(SDL_AudioStream* stream);
bool SDL_UnlockAudioStream(SDL_AudioStream* stream);

// --- Asking for the installed game (Desktop/InstalledGame.cpp) ---------------

void SDL_PumpEvents();
const Uint32 SDL_MESSAGEBOX_INFORMATION = 0x40;
const Uint32 SDL_MESSAGEBOX_BUTTON_RETURNKEY_DEFAULT = 1;
const Uint32 SDL_MESSAGEBOX_BUTTON_ESCAPEKEY_DEFAULT = 2;
struct SDL_MessageBoxButtonData {
    Uint32 flags;
    i32 buttonID;
    const char* text;
};
struct SDL_MessageBoxData {
    Uint32 flags;
    SDL_Window* window;
    const char* title;
    const char* message;
    i32 numbuttons;
    const SDL_MessageBoxButtonData* buttons;
};
bool SDL_ShowMessageBox(const SDL_MessageBoxData* box, i32* pressed);
using SDL_DialogFileCallback = void(SDLCALL*)(void* data, const char* const* files, i32 filter);
// SDL2 has no such dialog: the callback gets the error at once, and
// HOMM3_DATA names the folder instead.
void SDL_ShowOpenFolderDialog(SDL_DialogFileCallback callback, void* data, SDL_Window* window,
                              const char* start, bool many);

}

#ifndef HOMM3_SDL2_ITSELF
#define SDL_arraysize(array) (sizeof(array) / sizeof((array)[0]))
using namespace sdl3on2;
#endif

#endif
