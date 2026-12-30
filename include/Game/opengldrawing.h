#ifndef HOMM3_OPENGLDRAWING_H
#define HOMM3_OPENGLDRAWING_H

#include <string>

#include "opengl.h"
#include "openglsettings.h"
#include "openglshaders.h"
#include "truecolor.h"

// A picture as the game draws it, row after row without a gap: pixels of 32
// bits with blue in the lowest byte, or RGB565 ones. The graphics card gets
// them as they are and widens RGB565 in its own way, as in the HD edition.
struct TOpenGlPicture {
    void* bits;
    i32 width;
    i32 height;
    bool trueColor;

    i32 PixelSize() const
    {
        return trueColor ? i32(sizeof(TPixel32)) : i32(sizeof(TPixel16));
    }
    size_t Size() const { return static_cast<size_t>(height) * width * PixelSize(); }
    // Where a pixel lies in memory.
    u8* At(i32 x, i32 y) const
    {
        return static_cast<u8*>(bits) + (static_cast<size_t>(y) * width + x) * PixelSize();
    }
};

// What the window shows in one frame.
struct TOpenGlFrame {
    // The whole picture, and the rows that changed since the last frame.
    TOpenGlPicture picture;
    i32 firstRow;
    i32 endRow;
    // The size of the window that is drawn into, and where the picture
    // lies in it, counted from its top left corner.
    i32 surfaceWidth;
    i32 surfaceHeight;
    RECT place;
    EOpenGlFilter filter;
    TOpenGlColors colors;
};

// The first pass of a filter that draws the picture once.
const EOpenGlShader NO_OPENGL_PASS = OPENGL_SHADER_COUNT;

// The programs of a filter (openglshaders.h).
struct TOpenGlPasses {
    // NO_OPENGL_PASS when the picture is drawn once.
    EOpenGlShader first;
    EOpenGlShader last;
    // The first pass draws the picture twice as large; otherwise it draws
    // it in the size it has in the window.
    bool firstDoubles;
    // The passes blend the pixels they read.
    bool smooth;
    // The strengths of the sharpening (coefs).
    float strength;
    float secondStrength;
};
const TOpenGlPasses& OpenGlPasses(EOpenGlFilter filter);

// Draws frames with the OpenGL context that is current on the thread that
// made it. Deleting it needs that context too.
class TOpenGlDrawing {
public:
    virtual ~TOpenGlDrawing() {}
    // Take the rows that changed and draw the picture with black round it.
    virtual void Draw(const TOpenGlFrame& frame) = 0;
};

// For OpenGL 1: the picture on one or more textures, its pixels nearest or
// blended.
TOpenGlDrawing* NewFixedOpenGlDrawing(i32 version, i32 width, i32 height, bool trueColor);
// From OpenGL 2 on, with the programs of openglshaders.h; from OpenGL 3 on
// with those of two passes. shaderVersion is the line each program begins
// with. NULL when the driver does not take the simplest program.
TOpenGlDrawing* NewShaderOpenGlDrawing(const TOpenGlFunctions& gl, const TOpenGlShaderTexts& texts,
                                       const std::string& shaderVersion, i32 version, i32 width,
                                       i32 height, bool trueColor);

#endif
