// The drawing of the screen with programs of the graphics card
// (Programs.h), in OpenGL 3.2 and later.
#include "Programs.h"

#include "../Host.h"

#include <SDL3/SDL.h>
// Only the types of the functions: they are asked for by name.
#define GL_GLEXT_PROTOTYPES 1
#include <SDL3/SDL_opengl.h>

#include <algorithm>
#include <cmath>
#include <cstring>

namespace platform::window {

#define HOMM3_OPENGL_FUNCTIONS(X) \
    X(ActiveTexture) X(AttachShader) X(BindAttribLocation) X(BindBuffer) X(BindFramebuffer) \
    X(BindTexture) X(BindVertexArray) X(BufferData) X(CheckFramebufferStatus) X(Clear) \
    X(ClearColor) X(CompileShader) X(CreateProgram) X(CreateShader) X(DeleteBuffers) \
    X(DeleteFramebuffers) X(DeleteProgram) X(DeleteShader) X(DeleteTextures) \
    X(DeleteVertexArrays) X(DrawArrays) X(EnableVertexAttribArray) X(FramebufferTexture2D) \
    X(GenBuffers) X(GenFramebuffers) X(GenTextures) X(GenVertexArrays) X(GetProgramiv) \
    X(GetShaderInfoLog) X(GetShaderiv) X(GetString) X(GetUniformLocation) X(LinkProgram) \
    X(PixelStorei) X(ShaderSource) X(TexImage2D) X(TexParameteri) X(TexSubImage2D) \
    X(Uniform1i) X(Uniform2f) X(Uniform4f) X(UseProgram) X(VertexAttribPointer) X(Viewport)

struct OpenGl {
#define HOMM3_OPENGL_FUNCTION(name) decltype(&gl##name) name = nullptr;
    HOMM3_OPENGL_FUNCTIONS(HOMM3_OPENGL_FUNCTION)
#undef HOMM3_OPENGL_FUNCTION

    bool load()
    {
#define HOMM3_OPENGL_FUNCTION(name) \
        name = reinterpret_cast<decltype(name)>(SDL_GL_GetProcAddress("gl" #name)); \
        if (!name) { \
            host::log("scaling: OpenGL has no gl" #name); \
            return false; \
        }
        HOMM3_OPENGL_FUNCTIONS(HOMM3_OPENGL_FUNCTION)
#undef HOMM3_OPENGL_FUNCTION
        return true;
    }
};

namespace {

// The programs of a filter, whether the first pass draws the picture twice
// as large or in the size it has in the window, whether the passes blend
// the pixels they read, and the two strengths of the sharpening.
struct Passes {
    Program first;
    Program last;
    bool firstDoubles;
    bool smooth;
    float strength;
    float secondStrength;
};

const Passes kPasses[scalingFilterCount] = {
    { Program::None, Program::Plain, false, false, 0.0f, 0.0f },
    { Program::None, Program::Plain, false, true, 0.0f, 0.0f },
    { Program::None, Program::Sharper, false, true, 0.125f, 0.0f },
    { Program::None, Program::Sharper, false, true, 0.25f, 0.0f },
    { Program::None, Program::Sharper, false, true, 0.5f, 0.0f },
    { Program::None, Program::Sharpen, false, true, 0.2f, 0.0f },
    { Program::None, Program::Hermite, false, true, 0.0f, 0.0f },
    { Program::None, Program::Cubic, false, false, 0.0f, 0.0f },
    { Program::None, Program::Lanczos, false, false, 0.0f, 0.0f },
    { Program::Sai, Program::Sharper, true, true, 0.25f, 0.0f },
    { Program::Sai, Program::Sharpen, true, true, 0.25f, 0.0f },
    { Program::Sai, Program::RcasSharpen, true, true, 0.6f, 0.11f },
    { Program::Easu, Program::Rcas, false, false, 0.7f, 0.0f },
    { Program::EasuHeroic, Program::Rcas, false, false, 0.7f, 0.0f },
    { Program::EasuCustom, Program::RcasCustom, false, false, 0.65f, 0.0f },
};

// The color controls that are not neutral, each with the #define that
// builds it into the last pass.
enum {
    controlHueLeft = 0x1,
    controlHueRight = 0x2,
    controlSaturation = 0x4,
    controlInputEach = 0x8,
    controlInputAll = 0x10,
    controlGammaEach = 0x20,
    controlGammaAll = 0x40,
    controlOutputEach = 0x80,
    controlOutputAll = 0x100
};
const char* const kControlNames[] = {
    "LEV_HUE_L", "LEV_HUE_R", "LEV_SAT", "LEV_IN_RGB", "LEV_IN_A", "LEV_GAMMA_RGB",
    "LEV_GAMMA_A", "LEV_OUT_RGB", "LEV_OUT_A",
};

// Whether red, green or blue has a value of its own.
bool eachDiffers(const float* values, float neutral)
{
    return values[ScreenColors::channelRed] != neutral
        || values[ScreenColors::channelGreen] != neutral
        || values[ScreenColors::channelBlue] != neutral;
}

bool allDiffers(const float* values, float neutral)
{
    return values[ScreenColors::channelAll] != neutral;
}

i32 controlsOf(const ScreenColors& colors)
{
    i32 controls = 0;
    if (colors.hue < colorNeutral)
        controls |= controlHueLeft;
    else if (colors.hue > colorNeutral)
        controls |= controlHueRight;
    if (colors.saturation != colorNeutral)
        controls |= controlSaturation;
    if (eachDiffers(colors.inputLeft, levelBlack) || eachDiffers(colors.inputRight, levelFull))
        controls |= controlInputEach;
    if (allDiffers(colors.inputLeft, levelBlack) || allDiffers(colors.inputRight, levelFull))
        controls |= controlInputAll;
    if (eachDiffers(colors.gamma, colorNeutral))
        controls |= controlGammaEach;
    if (allDiffers(colors.gamma, colorNeutral))
        controls |= controlGammaAll;
    if (eachDiffers(colors.outputLeft, levelBlack) || eachDiffers(colors.outputRight, levelFull))
        controls |= controlOutputEach;
    if (allDiffers(colors.outputLeft, levelBlack) || allDiffers(colors.outputRight, levelFull))
        controls |= controlOutputAll;
    return controls;
}

// What a gamma setting raises a channel to: 1 over 1 for 0.5, 1 over 10 for
// 1. The digits are the HD mod's, and a gamma of 0 has no exponent.
float gammaExponent(float gamma)
{
    const double curve = std::pow(gamma * 2.0, 3.32);
    return static_cast<float>(1.0 / std::max(curve, 0.000001));
}

// The smallest power of two that holds size.
i32 powerOfTwo(i32 size)
{
    i32 power = 1;
    while (power < size)
        power *= 2;
    return power;
}

// The filters read up to this many pixels past the ones they draw.
const i32 kFilterReach = 4;

// The two rectangles that are drawn (see below), four corners each.
const i32 kPictureCorners = 0;
const i32 kSecondPassCorners = 4;

// What the vertex program gets of a corner, two numbers each.
const GLuint kPlaceNumber = 0;
const GLuint kTexturePlaceNumber = 1;

}

// The picture lies in the corner of a square texture whose side is a power
// of two, its edges repeated beyond it (upload): the place of a pixel then
// has no remainder in binary.
//
//     0 +--------+  0
//       | picture|
//       |        |  height / side
//       +- - - - +
//       | edge   |
//       +--------+  1
//
// The picture is drawn upright into the window or, by a first pass, into a
// texture. OpenGL counts rows from the bottom, so the picture's last row is
// row 0 of that texture, and the second pass takes it from there.
//
//     corners 0..3 (the picture)      corners 4..7 (the second pass)
//     0--1   0                        0--1   1
//     |  |                            |  |
//     3--2   height / side            3--2   0
Programs::Programs(std::unique_ptr<OpenGl> gl, const ScreenFormat& format,
                   const std::string& library)
    : m_gl(std::move(gl)), m_format(format), m_texts(library),
      m_side(powerOfTwo(std::max(format.width, format.height)))
{
    // 4.60 becomes 460, the number of the #version line.
    const char* text = reinterpret_cast<const char*>(m_gl->GetString(GL_SHADING_LANGUAGE_VERSION));
    i32 major = 1;
    i32 minor = 50;
    if (text)
        SDL_sscanf(text, "%d.%d", &major, &minor);
    m_version = "#version " + std::to_string(std::clamp(major * 100 + minor, 150, 460)) + "\n";

    const float right = static_cast<float>(format.width) / m_side;
    const float bottom = static_cast<float>(format.height) / m_side;
    const float corners[][4] = {
        // across, up, and the place in the texture
        { -1.0f, 1.0f, 0.0f, 0.0f },    { 1.0f, 1.0f, right, 0.0f },
        { 1.0f, -1.0f, right, bottom }, { -1.0f, -1.0f, 0.0f, bottom },
        { -1.0f, 1.0f, 0.0f, 1.0f },    { 1.0f, 1.0f, 1.0f, 1.0f },
        { 1.0f, -1.0f, 1.0f, 0.0f },    { -1.0f, -1.0f, 0.0f, 0.0f },
    };
    m_gl->GenVertexArrays(1, &m_array);
    m_gl->BindVertexArray(m_array);
    m_gl->GenBuffers(1, &m_corners);
    m_gl->BindBuffer(GL_ARRAY_BUFFER, m_corners);
    m_gl->BufferData(GL_ARRAY_BUFFER, sizeof(corners), corners, GL_STATIC_DRAW);
    m_gl->EnableVertexAttribArray(kPlaceNumber);
    m_gl->VertexAttribPointer(kPlaceNumber, 2, GL_FLOAT, GL_FALSE, sizeof(corners[0]), nullptr);
    m_gl->EnableVertexAttribArray(kTexturePlaceNumber);
    m_gl->VertexAttribPointer(kTexturePlaceNumber, 2, GL_FLOAT, GL_FALSE, sizeof(corners[0]),
                              reinterpret_cast<const void*>(2 * sizeof(float)));

    m_gl->ActiveTexture(GL_TEXTURE0);
    m_gl->GenTextures(1, &m_texture);
    m_gl->BindTexture(GL_TEXTURE_2D, m_texture);
    m_gl->TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    m_gl->TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    m_gl->TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAX_LEVEL, 0);
    const std::vector<u32> black(static_cast<std::size_t>(m_side) * m_side);
    m_gl->PixelStorei(GL_UNPACK_ALIGNMENT, 1);
    m_gl->TexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, m_side, m_side, 0, GL_BGRA, GL_UNSIGNED_BYTE,
                     black.data());
}

std::unique_ptr<Programs> Programs::open(const ScreenFormat& format, const std::string& library)
{
    auto gl = std::make_unique<OpenGl>();
    if (!gl->load())
        return nullptr;
    std::unique_ptr<Programs> programs(new Programs(std::move(gl), format, library));
    if (!programs->find(Program::Plain, 0).name)
        return nullptr;
    return programs;
}

Programs::~Programs()
{
    m_gl->UseProgram(0);
    for (const Built& built : m_built) {
        if (built.name)
            m_gl->DeleteProgram(built.name);
    }
    if (m_target)
        m_gl->DeleteTextures(1, &m_target);
    if (m_framebuffer)
        m_gl->DeleteFramebuffers(1, &m_framebuffer);
    m_gl->DeleteTextures(1, &m_texture);
    m_gl->DeleteBuffers(1, &m_corners);
    m_gl->DeleteVertexArrays(1, &m_array);
}

u32 Programs::compile(u32 kind, const std::string& text)
{
    const GLuint shader = m_gl->CreateShader(kind);
    const char* start = text.c_str();
    m_gl->ShaderSource(shader, 1, &start, nullptr);
    m_gl->CompileShader(shader);
    GLint compiled = GL_FALSE;
    m_gl->GetShaderiv(shader, GL_COMPILE_STATUS, &compiled);
    if (compiled)
        return shader;
    char log[1024] = "";
    m_gl->GetShaderInfoLog(shader, sizeof(log), nullptr, log);
    host::report("scaling", "OpenGL does not take a filter's program: %s", log);
    m_gl->DeleteShader(shader);
    return 0;
}

Programs::Built Programs::find(Program program, i32 controls)
{
    for (const Built& built : m_built) {
        if (built.program == program && built.controls == controls)
            return built;
    }

    Built built = {};
    built.program = program;
    built.controls = controls;
    const std::string text = m_texts.fragment(program);
    if (!text.empty()) {
        std::string start = m_version;
        for (std::size_t i = 0; i < std::size(kControlNames); ++i) {
            if (controls & (1 << i))
                start += std::string("#define ") + kControlNames[i] + "\n";
        }
        const GLuint vertex = compile(GL_VERTEX_SHADER, start + ProgramTexts::vertex());
        const GLuint fragment = compile(GL_FRAGMENT_SHADER, start + text);
        if (vertex && fragment) {
            const GLuint name = m_gl->CreateProgram();
            m_gl->BindAttribLocation(name, kPlaceNumber, "vCoord");
            m_gl->BindAttribLocation(name, kTexturePlaceNumber, "vTex");
            m_gl->AttachShader(name, vertex);
            m_gl->AttachShader(name, fragment);
            m_gl->LinkProgram(name);
            GLint linked = GL_FALSE;
            m_gl->GetProgramiv(name, GL_LINK_STATUS, &linked);
            if (linked) {
                built.name = name;
                built.texSize = m_gl->GetUniformLocation(name, "texSize");
                built.dstSize = m_gl->GetUniformLocation(name, "dstSize");
                built.coefs = m_gl->GetUniformLocation(name, "coefs");
                built.satHue = m_gl->GetUniformLocation(name, "satHue");
                built.inLeft = m_gl->GetUniformLocation(name, "in_left");
                built.inRight = m_gl->GetUniformLocation(name, "in_right");
                built.gamma = m_gl->GetUniformLocation(name, "gamma");
                built.outLeft = m_gl->GetUniformLocation(name, "out_left");
                built.outRight = m_gl->GetUniformLocation(name, "out_right");
                m_gl->UseProgram(name);
                m_gl->Uniform1i(m_gl->GetUniformLocation(name, "tex01"), 0);
            } else {
                host::report("scaling", "OpenGL does not link a filter's program");
                m_gl->DeleteProgram(name);
            }
        }
        // A program keeps its shaders as long as it needs them.
        if (vertex)
            m_gl->DeleteShader(vertex);
        if (fragment)
            m_gl->DeleteShader(fragment);
    }
    m_built.push_back(built);
    return built;
}

bool Programs::has(ScalingFilter filter)
{
    const Passes& passes = kPasses[filter];
    return find(passes.last, 0).name
        && (passes.first == Program::None || find(passes.first, 0).name);
}

// The last column and row are repeated beyond the picture, as far as a
// filter reads, so that the edge does not blend with the black there:
//
//     +---------+--+
//     | picture |cc|  c: the last column
//     |         |cc|
//     +---------+--+
//     |rrrrrrrrrrrr|  r: the last row
//     +------------+
void Programs::upload(const void* pixels)
{
    const GLenum order = m_format.trueColor ? GL_BGRA : GL_RGB;
    const GLenum type = m_format.trueColor ? GL_UNSIGNED_BYTE : GL_UNSIGNED_SHORT_5_6_5;
    const i32 pixelSize = m_format.trueColor ? 4 : 2;
    const i32 width = m_format.width;
    const i32 height = m_format.height;
    const char* picture = static_cast<const char*>(pixels);
    m_gl->BindTexture(GL_TEXTURE_2D, m_texture);
    m_gl->PixelStorei(GL_UNPACK_ALIGNMENT, pixelSize);
    m_gl->TexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, width, height, order, type, pixels);

    const i32 columns = std::min(m_side - width, kFilterReach);
    const i32 rows = std::min(m_side - height, kFilterReach);
    std::vector<char> strip;
    auto repeat = [&](i32 x, i32 y) {
        const char* pixel = picture + (static_cast<std::size_t>(y) * width + x) * pixelSize;
        strip.insert(strip.end(), pixel, pixel + pixelSize);
    };
    if (columns > 0) {
        for (i32 y = 0; y < height; ++y) {
            for (i32 x = 0; x < columns; ++x)
                repeat(width - 1, y);
        }
        m_gl->TexSubImage2D(GL_TEXTURE_2D, 0, width, 0, columns, height, order, type, strip.data());
    }
    if (rows > 0) {
        strip.clear();
        for (i32 y = 0; y < rows; ++y) {
            for (i32 x = 0; x < width + columns; ++x)
                repeat(std::min(x, width - 1), height - 1);
        }
        m_gl->TexSubImage2D(GL_TEXTURE_2D, 0, 0, height, width + columns, rows, order, type,
                            strip.data());
    }
}

bool Programs::prepareTarget(i32 width, i32 height)
{
    if (!m_target) {
        m_gl->GenTextures(1, &m_target);
        m_gl->BindTexture(GL_TEXTURE_2D, m_target);
        m_gl->TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        m_gl->TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        m_gl->TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAX_LEVEL, 0);
        m_gl->GenFramebuffers(1, &m_framebuffer);
    }
    m_gl->BindFramebuffer(GL_FRAMEBUFFER, m_framebuffer);
    if (m_targetWidth == width && m_targetHeight == height)
        return true;
    m_gl->BindTexture(GL_TEXTURE_2D, m_target);
    m_gl->TexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, width, height, 0, GL_RGBA, GL_UNSIGNED_BYTE,
                     nullptr);
    m_gl->FramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, m_target, 0);
    if (m_gl->CheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE) {
        host::report("scaling", "OpenGL does not draw into a texture of %d x %d", width, height);
        m_targetWidth = m_targetHeight = 0;
        m_gl->BindFramebuffer(GL_FRAMEBUFFER, 0);
        return false;
    }
    m_targetWidth = width;
    m_targetHeight = height;
    return true;
}

void Programs::setColors(const Built& built, const ScreenColors& colors)
{
    auto channels = [&](GLint location, const float* values) {
        m_gl->Uniform4f(location, values[ScreenColors::channelRed],
                        values[ScreenColors::channelGreen], values[ScreenColors::channelBlue],
                        values[ScreenColors::channelAll]);
    };
    // On either side of the neutral hue the way along the spline goes from 0
    // to 1, so that each end of the range has the channels change places.
    const float way = colors.hue * 2.0f - (colors.hue < colorNeutral ? 0.0f : 1.0f);
    // A saturation of 0.5 gives 1, the colors as they are, and one of 1
    // gives 3: the exponent is the logarithm of 3 to base 2.
    m_gl->Uniform2f(built.satHue,
                    static_cast<float>(std::pow(colors.saturation * 2.0, 1.584962500721156)), way);
    channels(built.inLeft, colors.inputLeft);
    channels(built.inRight, colors.inputRight);
    float exponents[ScreenColors::channelCount];
    for (i32 channel = 0; channel < ScreenColors::channelCount; ++channel)
        exponents[channel] = gammaExponent(colors.gamma[channel]);
    channels(built.gamma, exponents);
    channels(built.outLeft, colors.outputLeft);
    channels(built.outRight, colors.outputRight);
}

bool Programs::drawFiltered(ScalingFilter filter, i32 windowWidth, i32 windowHeight,
                            const PicturePlace& place, const ScreenColors& colors)
{
    const Passes& passes = kPasses[filter];
    const bool twice = passes.first != Program::None;
    const Built last = find(passes.last, controlsOf(colors));
    if (!last.name)
        return false;

    auto setSizes = [&](const Built& built, i32 texWidth, i32 texHeight, i32 dstWidth,
                        i32 dstHeight) {
        m_gl->Uniform2f(built.texSize, static_cast<float>(texWidth), static_cast<float>(texHeight));
        m_gl->Uniform2f(built.dstSize, static_cast<float>(dstWidth), static_cast<float>(dstHeight));
    };
    auto bind = [&](GLuint texture) {
        const GLint blend = passes.smooth ? GL_LINEAR : GL_NEAREST;
        m_gl->BindTexture(GL_TEXTURE_2D, texture);
        m_gl->TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, blend);
        m_gl->TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, blend);
    };
    i32 texWidth = m_side;
    i32 texHeight = m_side;
    if (twice) {
        const Built first = find(passes.first, 0);
        const i32 targetWidth = passes.firstDoubles ? m_format.width * 2 : place.width;
        const i32 targetHeight = passes.firstDoubles ? m_format.height * 2 : place.height;
        if (!first.name || !prepareTarget(targetWidth, targetHeight))
            return false;
        m_gl->Viewport(0, 0, targetWidth, targetHeight);
        m_gl->UseProgram(first.name);
        // The whole texture as it would be drawn.
        setSizes(first, m_side, m_side, targetWidth * m_side / m_format.width,
                 targetHeight * m_side / m_format.height);
        bind(m_texture);
        m_gl->DrawArrays(GL_TRIANGLE_FAN, kPictureCorners, 4);
        m_gl->BindFramebuffer(GL_FRAMEBUFFER, 0);
        if (passes.last == Program::Sharpen) {
            // The pixels of the window.
            texWidth = place.width;
            texHeight = place.height;
        }
        // RCAS compares pixels a step apart that is not one of the
        // window's: as in the HD mod it is the first pass's picture over the
        // side of the game picture's texture.
    }

    m_gl->Viewport(0, 0, windowWidth, windowHeight);
    m_gl->ClearColor(0.0f, 0.0f, 0.0f, 1.0f);
    m_gl->Clear(GL_COLOR_BUFFER_BIT);
    m_gl->Viewport(place.left, windowHeight - place.top - place.height, place.width, place.height);
    m_gl->UseProgram(last.name);
    setSizes(last, texWidth, texHeight, place.width, place.height);
    m_gl->Uniform2f(last.coefs, passes.strength, passes.secondStrength);
    setColors(last, colors);
    bind(twice ? m_target : m_texture);
    m_gl->DrawArrays(GL_TRIANGLE_FAN, twice ? kSecondPassCorners : kPictureCorners, 4);
    return true;
}

void Programs::draw(const void* pixels, i32 windowWidth, i32 windowHeight,
                    const PicturePlace& place, const Scaling& scaling)
{
    upload(pixels);
    if (drawFiltered(scaling.filter, windowWidth, windowHeight, place, scaling.colors))
        return;
    const ScalingFilter other = has(scalingHermite) ? scalingHermite : scalingLinear;
    if (m_replaced != scaling.filter) {
        host::log("scaling: filter %d is not to be had, %s in its place", scaling.filter,
                  other == scalingHermite ? "Hermite" : "linear");
        m_replaced = scaling.filter;
    }
    drawFiltered(other, windowWidth, windowHeight, place, scaling.colors);
}

}
