#ifndef HOMM3_DRAWPROBE_H
#define HOMM3_DRAWPROBE_H

// A watch over see-through drawing for the POSIX build (docs/porting.md,
// Drawing). A shadow, an alpha blend or a dimming depends on the pixel
// below it. Repeated on a pixel that nobody restored, it darkens again.
// The Win32 programs compile none of it.
//
//     epoch 1   ground 40   shadow -> 30      recorded: 30, this object
//     shown     ...
//     epoch 2   restored 40 shadow -> 30      nothing to say
//     epoch 2   still 30    shadow -> 22      reported

#ifdef _WIN32

#define HOMM3_PROBE_SEE_THROUGH(kind, object, x, y, w, h)
#define HOMM3_PROBE_DIMMING(kind, object, bitmap, x, y, w, h)
#define HOMM3_PROBE_PAUSE(paused)
#define HOMM3_PROBE_FORGET()

#else

#include <cstdint>
#include <vector>

namespace draw_probe {

// How an operation changes the pixels that count: a shadow leaves half or
// three quarters of them, a blend mixes them. A map can hold an object
// twice in one place, and then its shadow is darker in each frame.
enum TKind { PROBE_SHADOW, PROBE_MAP_SHADOW, PROBE_BLEND };

typedef void (*TReporter)(const char* operation, int pixels, int left, int top, int right,
                          int bottom);

// Watches the pixels of a bitmap; without one, nothing is recorded.
void watch(const unsigned short* pixels, int width, int height, TReporter report);
// The player has seen what was drawn so far.
void shown();
// The background itself changed: what was drawn before says nothing.
void forget();
// While paused, as for a reference picture, nothing is recorded.
void pause(bool paused);

// Pauses the watch until the end of its scope, if asked.
class Pause {
public:
    explicit Pause(bool paused) : m_paused(paused)
    {
        if (m_paused)
            pause(true);
    }
    ~Pause()
    {
        if (m_paused)
            pause(false);
    }

private:
    bool m_paused;
};

// Lives for one drawing operation. Without an object, the size of the
// shaded rectangle tells it from others.
class SeeThrough {
public:
    SeeThrough(const char* operation, TKind kind, const void* object, int x, int y,
               const unsigned short* destination, int pitch, int left, int top, int width,
               int height, int clipWidth, int clipHeight);
    ~SeeThrough();

private:
    const char* m_operation;
    TKind m_kind;
    std::uintptr_t m_object;
    int m_x, m_y;
    int m_left, m_top, m_width, m_height;
    std::vector<unsigned short> m_before;
};

}

#define HOMM3_PROBE_PAUSE(paused) draw_probe::Pause probe_pause(paused)
#define HOMM3_PROBE_FORGET() draw_probe::forget()
#define HOMM3_PROBE_SEE_THROUGH(kind, object, x, y, w, h)                               \
    draw_probe::SeeThrough see_through(__func__, draw_probe::kind, object, dx - (x),    \
                                       dy - (y), dst, dpitch, dx, dy, w, h, dw, dh)
#define HOMM3_PROBE_DIMMING(kind, object, bitmap, x, y, w, h)                           \
    draw_probe::SeeThrough see_through(__func__, draw_probe::kind, object, x, y,        \
                                       (bitmap)->GetMap(), (bitmap)->GetPitch(), x, y,  \
                                       w, h, (bitmap)->GetWidth(), (bitmap)->GetHeight())

#endif

#endif
