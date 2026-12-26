// SDL3's calls (include/SDL3/SDL.h) through SDL2.
//
// Compiled with HOMM3_SDL2_ITSELF: here a plain SDL name is SDL2's, and
// sdl3on2:: names the other.
#include "include/SDL3/SDL.h"

#include "Device.h"

#define SDL_MAIN_HANDLED
#include <SDL.h>

#include <algorithm>
#include <cstdlib>
#include <cstring>
#include <vector>

namespace three = sdl3on2;

namespace {

::SDL_Window* own(three::SDL_Window* window)
{
    return reinterpret_cast<::SDL_Window*>(window);
}

::SDL_Renderer* own(three::SDL_Renderer* renderer)
{
    return reinterpret_cast<::SDL_Renderer*>(renderer);
}

// The library's own number is in SDL_version.h's macros.
const i32 kMinor = SDL_MINOR_VERSION;
const i32 kPatch = SDL_PATCHLEVEL;

bool takeKey(const ::SDL_KeyboardEvent& from, three::SDL_Event& to)
{
    to.type = from.type == ::SDL_KEYDOWN ? three::SDL_EVENT_KEY_DOWN : three::SDL_EVENT_KEY_UP;
    to.key.scancode = static_cast<three::SDL_Scancode>(from.keysym.scancode);
    to.key.key = static_cast<three::SDL_Keycode>(from.keysym.sym);
    to.key.mod = from.keysym.mod;
    to.key.down = from.type == ::SDL_KEYDOWN;
    to.key.repeat = from.repeat != 0;
    return true;
}

bool takeWindow(const ::SDL_WindowEvent& from, three::SDL_Event& to)
{
    switch (from.event) {
    case SDL_WINDOWEVENT_EXPOSED: to.type = three::SDL_EVENT_WINDOW_EXPOSED; return true;
    case SDL_WINDOWEVENT_RESIZED: to.type = three::SDL_EVENT_WINDOW_RESIZED; return true;
    case SDL_WINDOWEVENT_SIZE_CHANGED:
        to.type = three::SDL_EVENT_WINDOW_PIXEL_SIZE_CHANGED;
        return true;
    case SDL_WINDOWEVENT_MINIMIZED: to.type = three::SDL_EVENT_WINDOW_MINIMIZED; return true;
    case SDL_WINDOWEVENT_MAXIMIZED: to.type = three::SDL_EVENT_WINDOW_MAXIMIZED; return true;
    case SDL_WINDOWEVENT_RESTORED: to.type = three::SDL_EVENT_WINDOW_RESTORED; return true;
    case SDL_WINDOWEVENT_FOCUS_GAINED: to.type = three::SDL_EVENT_WINDOW_FOCUS_GAINED; return true;
    case SDL_WINDOWEVENT_FOCUS_LOST: to.type = three::SDL_EVENT_WINDOW_FOCUS_LOST; return true;
    case SDL_WINDOWEVENT_CLOSE: to.type = three::SDL_EVENT_WINDOW_CLOSE_REQUESTED; return true;
    }
    return false;
}

// False for an event the port has no use for. A finger's mouse events are
// among those: Switch/Controls.cpp reads the panel.
bool take(const ::SDL_Event& from, three::SDL_Event& to)
{
    switch (from.type) {
    case ::SDL_QUIT:
        to.type = three::SDL_EVENT_QUIT;
        return true;
    case ::SDL_WINDOWEVENT:
        return takeWindow(from.window, to);
    case ::SDL_KEYDOWN:
    case ::SDL_KEYUP:
        return takeKey(from.key, to);
    case ::SDL_MOUSEMOTION:
        if (from.motion.which == SDL_TOUCH_MOUSEID)
            return false;
        to.type = three::SDL_EVENT_MOUSE_MOTION;
        to.motion = { static_cast<float>(from.motion.x), static_cast<float>(from.motion.y) };
        return true;
    case ::SDL_MOUSEBUTTONDOWN:
    case ::SDL_MOUSEBUTTONUP:
        if (from.button.which == SDL_TOUCH_MOUSEID)
            return false;
        to.type = from.type == ::SDL_MOUSEBUTTONDOWN ? three::SDL_EVENT_MOUSE_BUTTON_DOWN
                                                     : three::SDL_EVENT_MOUSE_BUTTON_UP;
        to.button = { from.button.button, static_cast<float>(from.button.x),
                      static_cast<float>(from.button.y) };
        return true;
    }
    return false;
}

}

namespace sdl3on2 {

// SDL2's header has made macros of these two names.
#undef SDL_MINOR_VERSION
extern const i32 SDL_MINOR_VERSION;
const i32 SDL_MINOR_VERSION = kMinor;
extern const i32 SDL_MICRO_VERSION;
const i32 SDL_MICRO_VERSION = kPatch;

bool SDL_Init(Uint32 flags)
{
    ::SDL_SetMainReady();
    return ::SDL_Init(flags) == 0;
}

bool SDL_InitSubSystem(Uint32 flags) { return ::SDL_InitSubSystem(flags) == 0; }
void SDL_QuitSubSystem(Uint32 flags) { ::SDL_QuitSubSystem(flags); }
void SDL_Quit() { ::SDL_Quit(); }
void SDL_PumpEvents() { ::SDL_PumpEvents(); }
i32 SDL_strcasecmp(const char* one, const char* other) { return ::SDL_strcasecmp(one, other); }
const char* SDL_GetError() { return ::SDL_GetError(); }

Uint64 SDL_GetTicksNS()
{
    static const Uint64 frequency = ::SDL_GetPerformanceFrequency();
    Uint64 count = ::SDL_GetPerformanceCounter();
    return count / frequency * 1000000000u + count % frequency * 1000000000u / frequency;
}

bool SDL_SetHint(const char* name, const char* value) { return ::SDL_SetHint(name, value); }

bool SDL_ShowSimpleMessageBox(Uint32 flags, const char* title, const char* message,
                              SDL_Window* window)
{
    return ::SDL_ShowSimpleMessageBox(flags, title, message, own(window)) == 0;
}

bool SDL_ShowMessageBox(const SDL_MessageBoxData* box, i32* pressed)
{
    std::vector<::SDL_MessageBoxButtonData> buttons;
    for (i32 i = 0; i < box->numbuttons; ++i)
        buttons.push_back({ box->buttons[i].flags, box->buttons[i].buttonID, box->buttons[i].text });
    const ::SDL_MessageBoxData asked = { box->flags, own(box->window), box->title, box->message,
                                        box->numbuttons, buttons.data(), nullptr };
    return ::SDL_ShowMessageBox(&asked, pressed) == 0;
}

void SDL_ShowOpenFolderDialog(SDL_DialogFileCallback callback, void* data, SDL_Window*, const char*,
                              bool)
{
    ::SDL_SetError("SDL2 has no folder dialog; set HOMM3_DATA");
    callback(data, nullptr, -1);
}

// --- Keys -------------------------------------------------------------------

const char* SDL_GetScancodeName(SDL_Scancode scancode)
{
    return ::SDL_GetScancodeName(static_cast<::SDL_Scancode>(scancode));
}

SDL_Scancode SDL_GetScancodeFromName(const char* name)
{
    return static_cast<SDL_Scancode>(::SDL_GetScancodeFromName(name));
}

SDL_Keycode SDL_GetKeyFromScancode(SDL_Scancode scancode, SDL_Keymod modifiers, bool)
{
    SDL_Keycode key = static_cast<SDL_Keycode>(
        ::SDL_GetKeyFromScancode(static_cast<::SDL_Scancode>(scancode)));
    bool shift = (modifiers & SDL_KMOD_SHIFT) != 0;
    if (key >= 'a' && key <= 'z')
        return shift != ((modifiers & SDL_KMOD_CAPS) != 0) ? key - 'a' + 'A' : key;
    static const char kPlain[] = "1234567890-=[]\\;'`,./";
    static const char kShifted[] = "!@#$%^&*()_+{}|:\"~<>?";
    if (shift && key > 0 && key < 0x80) {
        if (const char* found = std::strchr(kPlain, static_cast<char>(key)))
            return static_cast<u8>(kShifted[found - kPlain]);
    }
    return key;
}

// --- Events -----------------------------------------------------------------

bool SDL_PollEvent(SDL_Event* event)
{
    ::SDL_Event next;
    while (::SDL_PollEvent(&next)) {
        if (take(next, *event))
            return true;
    }
    return false;
}

bool SDL_ConvertEventToRenderCoordinates(SDL_Renderer*, SDL_Event*) { return true; }

// --- The window -------------------------------------------------------------

const char* SDL_GetCurrentVideoDriver() { return ::SDL_GetCurrentVideoDriver(); }
SDL_DisplayID SDL_GetPrimaryDisplay() { return 1; }

bool SDL_GetDisplayBounds(SDL_DisplayID, SDL_Rect* bounds)
{
    *bounds = {};
    if (platform::sdl2::displaySize(bounds->w, bounds->h))
        return true;
    ::SDL_Rect found;
    if (::SDL_GetDisplayBounds(0, &found) != 0)
        return false;
    *bounds = { found.x, found.y, found.w, found.h };
    return true;
}

bool SDL_CreateWindowAndRenderer(const char* title, i32 width, i32 height, SDL_WindowFlags flags,
                                 SDL_Window** window, SDL_Renderer** renderer)
{
    Uint32 windowFlags = 0;
    if (flags & SDL_WINDOW_RESIZABLE)
        windowFlags |= ::SDL_WINDOW_RESIZABLE;
    if (flags & SDL_WINDOW_FULLSCREEN)
        windowFlags |= ::SDL_WINDOW_FULLSCREEN_DESKTOP;
    ::SDL_Window* made = ::SDL_CreateWindow(title, SDL_WINDOWPOS_UNDEFINED,
                                            SDL_WINDOWPOS_UNDEFINED, width, height, windowFlags);
    if (!made)
        return false;
    ::Uint32 drawingFlags = ::SDL_RENDERER_TARGETTEXTURE;
    if (platform::sdl2::kWaitsForDisplay)
        drawingFlags |= ::SDL_RENDERER_PRESENTVSYNC;
    ::SDL_Renderer* drawing = ::SDL_CreateRenderer(made, -1, drawingFlags);
    if (!drawing) {
        ::SDL_DestroyWindow(made);
        return false;
    }
    *window = reinterpret_cast<SDL_Window*>(made);
    *renderer = reinterpret_cast<SDL_Renderer*>(drawing);
    return true;
}

bool SDL_GetRenderOutputSize(SDL_Renderer* renderer, i32* width, i32* height)
{
    return ::SDL_GetRendererOutputSize(own(renderer), width, height) == 0;
}

void SDL_DestroyWindow(SDL_Window* window) { ::SDL_DestroyWindow(own(window)); }

bool SDL_SetWindowFullscreen(SDL_Window* window, bool fullscreen)
{
    return ::SDL_SetWindowFullscreen(own(window),
                                     fullscreen ? ::SDL_WINDOW_FULLSCREEN_DESKTOP : 0) == 0;
}

bool SDL_SetWindowMouseGrab(SDL_Window* window, bool grabbed)
{
    ::SDL_SetWindowMouseGrab(own(window), grabbed ? SDL_TRUE : SDL_FALSE);
    return true;
}

// SDL2 has changed the window when it returns.
bool SDL_SyncWindow(SDL_Window*) { return true; }

bool SDL_RestoreWindow(SDL_Window* window)
{
    ::SDL_RestoreWindow(own(window));
    return true;
}

bool SDL_RaiseWindow(SDL_Window* window)
{
    ::SDL_RaiseWindow(own(window));
    return true;
}

bool SDL_ShowCursor() { return ::SDL_ShowCursor(SDL_ENABLE) >= 0; }
bool SDL_HideCursor() { return ::SDL_ShowCursor(SDL_DISABLE) >= 0; }

const char* SDL_GetRendererName(SDL_Renderer* renderer)
{
    static ::SDL_RendererInfo info;
    return ::SDL_GetRendererInfo(own(renderer), &info) == 0 ? info.name : nullptr;
}

void SDL_DestroyRenderer(SDL_Renderer* renderer) { ::SDL_DestroyRenderer(own(renderer)); }

bool SDL_SetRenderLogicalPresentation(SDL_Renderer* renderer, i32 width, i32 height,
                                      SDL_RendererLogicalPresentation)
{
    return ::SDL_RenderSetLogicalSize(own(renderer), width, height) == 0;
}

// The game's screen. SDL2 has no SDL_SCALEMODE_PIXELART; a picture twice as
// large in between does the same:
//
//   800 x 600 --nearest--> 1600 x 1200 --linear--> 960 x 720 or 1440 x 1080
//
// The pixels stay sharp and of equal size, and only their edges blend.
struct SDL_Texture {
    ::SDL_Renderer* renderer;
    ::SDL_Texture* pixels;
    ::SDL_Texture* doubled;  // null: straight to the window
    i32 width;
    i32 height;
};

SDL_Texture* SDL_CreateTexture(SDL_Renderer* renderer, SDL_PixelFormat, SDL_TextureAccess,
                               i32 width, i32 height)
{
    ::SDL_Texture* pixels = ::SDL_CreateTexture(own(renderer), ::SDL_PIXELFORMAT_RGB565,
                                                ::SDL_TEXTUREACCESS_STREAMING, width, height);
    if (!pixels)
        return nullptr;
    ::SDL_SetTextureScaleMode(pixels, ::SDL_ScaleModeNearest);
    return new SDL_Texture { own(renderer), pixels, nullptr, width, height };
}

void SDL_DestroyTexture(SDL_Texture* texture)
{
    if (texture->doubled)
        ::SDL_DestroyTexture(texture->doubled);
    ::SDL_DestroyTexture(texture->pixels);
    delete texture;
}

bool SDL_SetTextureScaleMode(SDL_Texture* texture, SDL_ScaleMode mode)
{
    if (texture->doubled)
        ::SDL_DestroyTexture(texture->doubled);
    texture->doubled = nullptr;
    if (mode == SDL_SCALEMODE_NEAREST)
        return true;
    texture->doubled = ::SDL_CreateTexture(texture->renderer, ::SDL_PIXELFORMAT_ARGB8888,
                                           ::SDL_TEXTUREACCESS_TARGET, texture->width * 2,
                                           texture->height * 2);
    return texture->doubled
        && ::SDL_SetTextureScaleMode(texture->doubled, ::SDL_ScaleModeLinear) == 0;
}

bool SDL_UpdateTexture(SDL_Texture* texture, const SDL_Rect*, const void* pixels, i32 pitch)
{
    return ::SDL_UpdateTexture(texture->pixels, nullptr, pixels, pitch) == 0;
}

bool SDL_RenderClear(SDL_Renderer* renderer) { return ::SDL_RenderClear(own(renderer)) == 0; }

bool SDL_RenderTexture(SDL_Renderer* renderer, SDL_Texture* texture, const SDL_FRect*,
                       const SDL_FRect*)
{
    ::SDL_Renderer* drawing = own(renderer);
    if (!texture->doubled)
        return ::SDL_RenderCopy(drawing, texture->pixels, nullptr, nullptr) == 0;
    bool drawn = ::SDL_SetRenderTarget(drawing, texture->doubled) == 0
        && ::SDL_RenderCopy(drawing, texture->pixels, nullptr, nullptr) == 0;
    // Back to the window, whatever failed.
    bool back = ::SDL_SetRenderTarget(drawing, nullptr) == 0;
    return drawn && back && ::SDL_RenderCopy(drawing, texture->doubled, nullptr, nullptr) == 0;
}

bool SDL_RenderPresent(SDL_Renderer* renderer)
{
    ::SDL_RenderPresent(own(renderer));
    return true;
}

// --- Sound ------------------------------------------------------------------

struct SDL_AudioStream {
    ::SDL_AudioDeviceID device = 0;
    SDL_AudioStreamCallback callback = nullptr;
    void* data = nullptr;
    // What is left to fill of the block SDL2 asked for, while it asks.
    Uint8* block = nullptr;
    i32 left = 0;
    bool placed = false;
};

namespace {

void SDLCALL fillBlock(void* data, Uint8* block, i32 bytes)
{
    SDL_AudioStream& stream = *static_cast<SDL_AudioStream*>(data);
    if (!stream.placed)
        platform::sdl2::placeSoundThread();
    stream.placed = true;
    stream.block = block;
    stream.left = bytes;
    stream.callback(stream.data, &stream, bytes, bytes);
    std::memset(stream.block, 0, static_cast<std::size_t>(stream.left));
    stream.left = 0;
}

}

const char* SDL_GetCurrentAudioDriver() { return ::SDL_GetCurrentAudioDriver(); }

SDL_AudioStream* SDL_OpenAudioDeviceStream(SDL_AudioDeviceID, const SDL_AudioSpec* spec,
                                           SDL_AudioStreamCallback callback, void* data)
{
    const char* frames = ::SDL_GetHint(SDL_HINT_AUDIO_DEVICE_SAMPLE_FRAMES);
    auto* stream = new SDL_AudioStream;
    stream->callback = callback;
    stream->data = data;
    ::SDL_AudioSpec wanted = {};
    wanted.freq = spec->freq;
    wanted.format = AUDIO_S16SYS;
    wanted.channels = static_cast<Uint8>(spec->channels);
    wanted.samples = static_cast<Uint16>(frames ? std::atoi(frames) : 1024);
    wanted.callback = fillBlock;
    wanted.userdata = stream;
    // No changes allowed: SDL2 converts if the device has another format.
    stream->device = ::SDL_OpenAudioDevice(nullptr, 0, &wanted, nullptr, 0);
    if (stream->device == 0) {
        delete stream;
        return nullptr;
    }
    return stream;
}

bool SDL_ResumeAudioStreamDevice(SDL_AudioStream* stream)
{
    ::SDL_PauseAudioDevice(stream->device, 0);
    return true;
}

void SDL_DestroyAudioStream(SDL_AudioStream* stream)
{
    ::SDL_CloseAudioDevice(stream->device);
    delete stream;
}

bool SDL_PutAudioStreamData(SDL_AudioStream* stream, const void* samples, i32 bytes)
{
    if (bytes > stream->left)
        return ::SDL_SetError("%d bytes for a block of %d", bytes, stream->left) == 0;
    std::memcpy(stream->block, samples, static_cast<std::size_t>(bytes));
    stream->block += bytes;
    stream->left -= bytes;
    return true;
}

bool SDL_LockAudioStream(SDL_AudioStream* stream)
{
    ::SDL_LockAudioDevice(stream->device);
    return true;
}

bool SDL_UnlockAudioStream(SDL_AudioStream* stream)
{
    ::SDL_UnlockAudioDevice(stream->device);
    return true;
}

}
