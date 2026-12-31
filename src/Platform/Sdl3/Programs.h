// Draws the game's screen into its window with programs of the graphics
// card, for the filters of Platform/Scaling.h that SDL's own renderer does
// not have. The programs' texts are in ProgramTexts.cpp.
#ifndef HOMM3_PLATFORM_PROGRAMS_H
#define HOMM3_PLATFORM_PROGRAMS_H

#include "ProgramTexts.h"

#include "Platform/Scaling.h"
#include "Platform/Window.h"

#include <memory>
#include <optional>
#include <vector>

namespace platform::window {

// Where the picture lies in the window, in its pixels, from the top left.
struct PicturePlace {
    i32 left;
    i32 top;
    i32 width;
    i32 height;
};

struct OpenGl;

class Programs {
public:
    // The window's OpenGL context is current, here and in every call. Null
    // if it cannot draw even the plain picture.
    static std::unique_ptr<Programs> open(const ScreenFormat& format, const std::string& library);
    ~Programs();
    Programs(const Programs&) = delete;
    Programs& operator=(const Programs&) = delete;

    // Whether the graphics card takes the programs of a filter.
    bool has(ScalingFilter filter);
    // The whole screen, with black round it.
    void draw(const void* pixels, i32 windowWidth, i32 windowHeight, const PicturePlace& place,
              const Scaling& scaling);

private:
    // A program made for some color controls.
    struct Built {
        Program program;
        i32 controls;
        // 0 when the graphics card does not take it.
        u32 name;
        i32 texSize;
        i32 dstSize;
        i32 coefs;
        i32 satHue;
        i32 inLeft;
        i32 inRight;
        i32 gamma;
        i32 outLeft;
        i32 outRight;
    };

    Programs(std::unique_ptr<OpenGl> gl, const ScreenFormat& format, const std::string& library);
    u32 compile(u32 kind, const std::string& text);
    // Built on first use.
    Built find(Program program, i32 controls);
    void upload(const void* pixels);
    // Draws with a filter; false when one of its programs does not work.
    bool drawFiltered(ScalingFilter filter, i32 windowWidth, i32 windowHeight,
                      const PicturePlace& place, const ScreenColors& colors);
    // The texture a first pass draws into, in this size.
    bool prepareTarget(i32 width, i32 height);
    void setColors(const Built& built, const ScreenColors& colors);

    std::unique_ptr<OpenGl> m_gl;
    const ScreenFormat m_format;
    const ProgramTexts m_texts;
    std::string m_version;
    // The side of the picture's texture.
    const i32 m_side;
    u32 m_array = 0;
    u32 m_corners = 0;
    u32 m_texture = 0;
    u32 m_framebuffer = 0;
    u32 m_target = 0;
    i32 m_targetWidth = 0;
    i32 m_targetHeight = 0;
    std::vector<Built> m_built;
    // The filter that another one was last shown for.
    std::optional<ScalingFilter> m_replaced;
};

}

#endif
