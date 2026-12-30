#include "platform.h"
#include <math.h>
#include <string.h>
#include <vector>

#include "opengldrawing.h"

#include "testdriver.h"
#include "truecolor.h"

// By EOpenGlFilter: first and last, firstDoubles, smooth, and the two
// strengths of the sharpening, 0 for a filter that does not sharpen.
static const TOpenGlPasses g_passes[OPENGL_FILTER_COUNT] = {
    {NO_OPENGL_PASS, OPENGL_SHADER_PLAIN, false, false, 0.0f, 0.0f},
    {NO_OPENGL_PASS, OPENGL_SHADER_PLAIN, false, true, 0.0f, 0.0f},
    {NO_OPENGL_PASS, OPENGL_SHADER_SHARPEN, false, true, 0.2f, 0.0f},
    {NO_OPENGL_PASS, OPENGL_SHADER_HERMITE, false, true, 0.0f, 0.0f},
    {NO_OPENGL_PASS, OPENGL_SHADER_CUBIC, false, false, 0.0f, 0.0f},
    {NO_OPENGL_PASS, OPENGL_SHADER_LANCZOS, false, false, 0.0f, 0.0f},
    {OPENGL_SHADER_2XSAI, OPENGL_SHADER_SHARPEN, true, true, 0.25f, 0.0f},
    {OPENGL_SHADER_2XSAI, OPENGL_SHADER_RCAS_SHARPEN, true, true, 0.6f, 0.11f},
    {OPENGL_SHADER_EASU, OPENGL_SHADER_RCAS, false, false, 0.7f, 0.0f},
    {OPENGL_SHADER_EASU_HEROIC, OPENGL_SHADER_RCAS, false, false, 0.7f, 0.0f},
    {OPENGL_SHADER_EASU_CUSTOM, OPENGL_SHADER_RCAS_CUSTOM, false, false, 0.65f, 0.0f}
};

const TOpenGlPasses& OpenGlPasses(EOpenGlFilter filter)
{
    return g_passes[filter];
}

double OpenGlGammaCurve(float gamma)
{
    // Of base 2, with the digits HD has: a gamma of 1 gives 10.
    const double logarithmOf10 = 3.32;
    return pow(gamma * 2.0, logarithmOf10);
}

namespace {
// The pictures' textures have one level, the full size, and no border.
const GLint FULL_SIZE_LEVEL = 0;
const GLint NO_TEXTURE_BORDER = 0;
// GL_UNPACK_ROW_LENGTH: a row in memory is as long as the one copied.
const GLint ROWS_WITHOUT_GAP = 0;

// The smallest power of two that holds size.
i32 PowerOfTwo(i32 size)
{
    i32 power = 1;
    while (power < size)
        power *= 2;
    return power;
}

bool HasExtension(const char* name)
{
    const char* extensions = reinterpret_cast<const char*>(glGetString(GL_EXTENSIONS));
    return extensions && strstr(extensions, name);
}

void SetTextureEdges(GLint wrap)
{
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, wrap);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, wrap);
}

void SetTextureSmooth(bool smooth)
{
    const GLint filter = smooth ? GL_LINEAR : GL_NEAREST;
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, filter);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, filter);
}

// What the card is told about the game's pixels.
GLenum FormatOf(bool trueColor)
{
    return trueColor ? GL_BGRA_EXT : GL_RGB;
}

GLenum TypeOf(bool trueColor)
{
    return trueColor ? GL_UNSIGNED_BYTE : GL_UNSIGNED_SHORT_5_6_5;
}

// Copy rows of a picture into the texture that is bound. x and y are the
// texture's top left pixel in the picture.
void CopyRows(const TOpenGlPicture& picture, i32 x, i32 y, i32 width, i32 firstRow, i32 endRow,
              GLenum format, GLenum type)
{
    glPixelStorei(GL_UNPACK_ALIGNMENT, picture.PixelSize());
    glPixelStorei(GL_UNPACK_ROW_LENGTH, picture.width);
    glTexSubImage2D(GL_TEXTURE_2D, FULL_SIZE_LEVEL, 0, firstRow - y, width, endRow - firstRow,
                    format, type, picture.At(x, firstRow));
    glPixelStorei(GL_UNPACK_ROW_LENGTH, ROWS_WITHOUT_GAP);
}

// The filters read up to this many pixels past the ones they draw.
const i32 FILTER_REACH = 4;

// The picture lies in the corner of a larger square texture. Its last column
// and row are repeated beyond it, as far as a filter reads, so that the edge
// does not blend with the black there:
//
//     +---------+--+
//     | picture |cc|  c: the last column, beside the rows that changed
//     |         |cc|
//     +---------+--+
//     |rrrrrrrrrrrr|  r: the last row, when it changed
//     +------------+
//
// part is the piece of the picture on the texture that is bound, whose side
// is given.
void RepeatEdges(const TOpenGlPicture& picture, const RECT& part, i32 side, i32 firstRow,
                 i32 endRow, GLenum format, GLenum type)
{
    const i32 width = part.right - part.left;
    const i32 height = part.bottom - part.top;
    const i32 columns = side - width < FILTER_REACH ? side - width : FILTER_REACH;
    const i32 rows = side - height < FILTER_REACH ? side - height : FILTER_REACH;
    const size_t pixelSize = picture.PixelSize();
    glPixelStorei(GL_UNPACK_ALIGNMENT, picture.PixelSize());
    if (columns > 0) {
        std::vector<u8> strip(static_cast<size_t>(endRow - firstRow) * columns * pixelSize);
        u8* to = &strip[0];
        for (i32 y = firstRow; y < endRow; ++y) {
            for (i32 x = 0; x < columns; ++x, to += pixelSize)
                memcpy(to, picture.At(part.right - 1, y), pixelSize);
        }
        glTexSubImage2D(GL_TEXTURE_2D, FULL_SIZE_LEVEL, width, firstRow - part.top, columns,
                        endRow - firstRow, format, type, &strip[0]);
    }
    if (rows > 0 && endRow == part.bottom) {
        const size_t rowSize = (width + columns) * pixelSize;
        std::vector<u8> strip(rows * rowSize);
        for (i32 y = 0; y < rows; ++y) {
            u8* const to = &strip[y * rowSize];
            memcpy(to, picture.At(part.left, part.bottom - 1), width * pixelSize);
            for (i32 x = width; x < width + columns; ++x)
                memcpy(to + x * pixelSize, picture.At(part.right - 1, part.bottom - 1), pixelSize);
        }
        glTexSubImage2D(GL_TEXTURE_2D, FULL_SIZE_LEVEL, 0, height, width + columns, rows, format,
                        type, &strip[0]);
    }
}

// A 32-bit pixel with red in the lowest byte.
u32 RedFirst(u32 pixel)
{
    return MakePixel32(BlueOfPixel32(pixel), GreenOfPixel32(pixel), RedOfPixel32(pixel));
}

// Black everywhere, and the output set to the picture's place. OpenGL
// counts rows from the bottom.
void StartWindow(const TOpenGlFrame& frame)
{
    glViewport(0, 0, frame.surfaceWidth, frame.surfaceHeight);
    glClearColor(0.0f, 0.0f, 0.0f, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT);
    glViewport(frame.place.left, frame.surfaceHeight - frame.place.bottom,
               frame.place.right - frame.place.left, frame.place.bottom - frame.place.top);
}

// OpenGL 1. A texture is square, its side a power of two and at most what
// the card allows, so a picture can need several:
//
//     +--------+--------+
//     | tile   | tile   |
//     |        |     :  |  the picture ends inside the last ones
//     +--------+--------+
//     | tile ..| tile   |
//     +--------+--------+
class TFixedDrawing : public TOpenGlDrawing {
public:
    TFixedDrawing(i32 version, i32 width, i32 height, bool trueColor);
    virtual ~TFixedDrawing();
    virtual void Draw(const TOpenGlFrame& frame);

private:
    struct TTile {
        GLuint texture;
        // The part of the picture on it.
        RECT part;
    };
    void CopyTile(const TTile& tile, const TOpenGlFrame& frame);

    i32 m_width;
    i32 m_height;
    i32 m_side;
    // The card takes the game's pixels as they are; for older ones they are
    // made into four bytes, red first, here.
    bool m_takesPixels;
    std::vector<u32> m_turned;
    std::vector<TTile> m_tiles;
};

TFixedDrawing::TFixedDrawing(i32 version, i32 width, i32 height, bool trueColor)
    : m_width(width), m_height(height), m_side(PowerOfTwo(width > height ? width : height)),
      m_takesPixels(version >= OPENGL_VERSION_1_2 || (trueColor && HasExtension("GL_EXT_bgra")))
{
    GLint largest = 0;
    glGetIntegerv(GL_MAX_TEXTURE_SIZE, &largest);
    if (largest > 0 && m_side > largest)
        m_side = largest;
    if (!m_takesPixels)
        m_turned.resize(width * height);
    const bool clampsToEdge = version >= OPENGL_VERSION_1_2 || HasExtension("GL_EXT_texture_edge_clamp")
        || HasExtension("GL_SGIS_texture_edge_clamp");
    for (i32 top = 0; top < height; top += m_side) {
        for (i32 left = 0; left < width; left += m_side) {
            TTile tile;
            tile.texture = NO_OPENGL_OBJECT;
            SetRect(&tile.part, left, top, left + m_side, top + m_side);
            if (tile.part.right > width)
                tile.part.right = width;
            if (tile.part.bottom > height)
                tile.part.bottom = height;
            glGenTextures(1, &tile.texture);
            glBindTexture(GL_TEXTURE_2D, tile.texture);
            SetTextureEdges(clampsToEdge ? GL_CLAMP_TO_EDGE : GL_CLAMP);
            glTexImage2D(GL_TEXTURE_2D, FULL_SIZE_LEVEL, GL_RGBA, m_side, m_side,
                         NO_TEXTURE_BORDER, GL_RGBA, GL_UNSIGNED_BYTE, NULL);
            m_tiles.push_back(tile);
        }
    }
    glTexEnvi(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_REPLACE);
    glEnable(GL_TEXTURE_2D);
}

TFixedDrawing::~TFixedDrawing()
{
    for (size_t i = 0; i < m_tiles.size(); ++i)
        glDeleteTextures(1, &m_tiles[i].texture);
}

void TFixedDrawing::CopyTile(const TTile& tile, const TOpenGlFrame& frame)
{
    i32 first = frame.firstRow;
    i32 end = frame.endRow;
    if (first < tile.part.top)
        first = tile.part.top;
    if (end > tile.part.bottom)
        end = tile.part.bottom;
    if (first >= end)
        return;
    TOpenGlPicture picture = frame.picture;
    if (!m_takesPixels) {
        picture.bits = &m_turned[0];
        picture.trueColor = true;
        for (i32 y = first; y < end; ++y) {
            const void* const from = frame.picture.At(0, y);
            u32* const to = &m_turned[static_cast<size_t>(y) * m_width];
            for (i32 x = tile.part.left; x < tile.part.right; ++x)
                to[x] = RedFirst(frame.picture.trueColor
                                     ? static_cast<const TPixel32*>(from)[x]
                                     : ShownPixel32FromRGB565(static_cast<const TPixel16*>(from)[x]));
        }
    }
    const GLenum format = m_takesPixels ? FormatOf(picture.trueColor) : GL_RGBA;
    const GLenum type = m_takesPixels ? TypeOf(picture.trueColor) : GL_UNSIGNED_BYTE;
    CopyRows(picture, tile.part.left, tile.part.top, tile.part.right - tile.part.left, first, end,
             format, type);
    RepeatEdges(picture, tile.part, m_side, first, end, format, type);
}

void TFixedDrawing::Draw(const TOpenGlFrame& frame)
{
    StartWindow(frame);
    // The picture's pixels are the coordinates, row 0 at the top.
    glMatrixMode(GL_PROJECTION);
    glLoadIdentity();
    glOrtho(0.0, m_width, m_height, 0.0, -1.0, 1.0);
    glMatrixMode(GL_MODELVIEW);
    glLoadIdentity();
    for (size_t i = 0; i < m_tiles.size(); ++i) {
        const TTile& tile = m_tiles[i];
        const RECT& part = tile.part;
        glBindTexture(GL_TEXTURE_2D, tile.texture);
        SetTextureSmooth(frame.filter != OPENGL_FILTER_NONE);
        CopyTile(tile, frame);
        const float right = static_cast<float>(part.right - part.left) / m_side;
        const float bottom = static_cast<float>(part.bottom - part.top) / m_side;
        glBegin(GL_TRIANGLE_FAN);
        glTexCoord2f(0.0f, 0.0f);
        glVertex2i(part.left, part.top);
        glTexCoord2f(right, 0.0f);
        glVertex2i(part.right, part.top);
        glTexCoord2f(right, bottom);
        glVertex2i(part.right, part.bottom);
        glTexCoord2f(0.0f, bottom);
        glVertex2i(part.left, part.bottom);
        glEnd();
    }
}

// The colour controls that are not neutral, each with the #define that
// builds it into the last pass.
enum EColorControl {
    CONTROLS_NONE = 0,
    CONTROL_HUE_LEFT = 0x1,
    CONTROL_HUE_RIGHT = 0x2,
    CONTROL_SATURATION = 0x4,
    CONTROL_INPUT_EACH = 0x8,
    CONTROL_INPUT_ALL = 0x10,
    CONTROL_GAMMA_EACH = 0x20,
    CONTROL_GAMMA_ALL = 0x40,
    CONTROL_OUTPUT_EACH = 0x80,
    CONTROL_OUTPUT_ALL = 0x100
};
const char* const kControlNames[] = {
    "LEV_HUE_L", "LEV_HUE_R", "LEV_SAT", "LEV_IN_RGB", "LEV_IN_A", "LEV_GAMMA_RGB",
    "LEV_GAMMA_A", "LEV_OUT_RGB", "LEV_OUT_A"
};
const i32 CONTROL_COUNT = sizeof(kControlNames) / sizeof(kControlNames[0]);

// Whether red, green or blue has a value of its own.
bool EachDiffers(const float* values, float neutral)
{
    return values[TOpenGlColors::CHANNEL_RED] != neutral
        || values[TOpenGlColors::CHANNEL_GREEN] != neutral
        || values[TOpenGlColors::CHANNEL_BLUE] != neutral;
}

bool AllDiffers(const float* values, float neutral)
{
    return values[TOpenGlColors::CHANNEL_ALL] != neutral;
}

i32 ColorControls(const TOpenGlColors& colors)
{
    i32 controls = CONTROLS_NONE;
    if (colors.hue < OPENGL_COLOR_NEUTRAL)
        controls |= CONTROL_HUE_LEFT;
    else if (colors.hue > OPENGL_COLOR_NEUTRAL)
        controls |= CONTROL_HUE_RIGHT;
    if (colors.saturation != OPENGL_COLOR_NEUTRAL)
        controls |= CONTROL_SATURATION;
    if (EachDiffers(colors.inputLeft, OPENGL_LEVEL_BLACK)
        || EachDiffers(colors.inputRight, OPENGL_LEVEL_FULL))
        controls |= CONTROL_INPUT_EACH;
    if (AllDiffers(colors.inputLeft, OPENGL_LEVEL_BLACK)
        || AllDiffers(colors.inputRight, OPENGL_LEVEL_FULL))
        controls |= CONTROL_INPUT_ALL;
    if (EachDiffers(colors.gamma, OPENGL_COLOR_NEUTRAL))
        controls |= CONTROL_GAMMA_EACH;
    if (AllDiffers(colors.gamma, OPENGL_COLOR_NEUTRAL))
        controls |= CONTROL_GAMMA_ALL;
    if (EachDiffers(colors.outputLeft, OPENGL_LEVEL_BLACK)
        || EachDiffers(colors.outputRight, OPENGL_LEVEL_FULL))
        controls |= CONTROL_OUTPUT_EACH;
    if (AllDiffers(colors.outputLeft, OPENGL_LEVEL_BLACK)
        || AllDiffers(colors.outputRight, OPENGL_LEVEL_FULL))
        controls |= CONTROL_OUTPUT_ALL;
    return controls;
}

float GammaExponent(float gamma)
{
    // A gamma of 0 has no exponent.
    const double smallestCurve = 0.000001;
    const double curve = OpenGlGammaCurve(gamma);
    return static_cast<float>(1.0 / (curve > smallestCurve ? curve : smallestCurve));
}

// OpenGL 2 and later. The picture lies in the corner of a square texture
// whose side is a power of two, its edges repeated beyond it
// (RepeatEdges): the place of a pixel then has no remainder in binary, and
// nearest pixels are the HD edition's even where two are as near.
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
class TShaderDrawing : public TOpenGlDrawing {
public:
    TShaderDrawing(const TOpenGlFunctions& gl, const TOpenGlShaderTexts& texts,
                   const std::string& shaderVersion, i32 version, i32 width, i32 height,
                   bool trueColor);
    virtual ~TShaderDrawing();
    // The index first: FindProgram adds the program, which moves the list.
    bool Works()
    {
        const size_t plain = FindProgram(OPENGL_SHADER_PLAIN, CONTROLS_NONE);
        return m_programs[plain].name != NO_OPENGL_OBJECT;
    }
    virtual void Draw(const TOpenGlFrame& frame);

private:
    // The two rectangles drawn above: the corners of one, the first corner of
    // each, and all of them.
    enum {
        CORNERS = 4,
        PICTURE_CORNERS = 0,
        SECOND_PASS_CORNERS = PICTURE_CORNERS + CORNERS,
        CORNER_COUNT = SECOND_PASS_CORNERS + CORNERS
    };
    // What the vertex program gets of a corner (vCoord and vTex), two
    // numbers each.
    enum {
        ATTRIBUTE_PLACE = 0,
        ATTRIBUTE_TEXTURE_PLACE = 1,
        ATTRIBUTE_COUNT = 2,
        ATTRIBUTE_NUMBERS = 2
    };
    // The unit whose texture the programs read (tex01).
    enum { TEXTURE_UNIT = 0 };

    struct TProgram {
        EOpenGlShader shader;
        i32 controls;
        // NO_OPENGL_OBJECT when the driver does not take the program.
        GLuint name;
        GLint texSize;
        GLint dstSize;
        GLint coefs;
        GLint satHue;
        GLint inLeft;
        GLint inRight;
        GLint gamma;
        GLint outLeft;
        GLint outRight;
    };

    GLuint Compile(GLenum type, const std::string& text);
    // A program made for some colour controls, built on first use; its
    // place in m_programs.
    size_t FindProgram(EOpenGlShader shader, i32 controls);
    // Draw with a filter; false when one of its programs does not work.
    bool DrawFiltered(EOpenGlFilter filter, const TOpenGlFrame& frame);
    // The texture a first pass draws into, in this size.
    bool PrepareTarget(i32 width, i32 height);
    void SetSizes(const TProgram& program, i32 texWidth, i32 texHeight, i32 dstWidth,
                  i32 dstHeight);
    void SetColors(const TProgram& program, const TOpenGlColors& colors);
    void SetChannels(GLint location, const float* values);

    const TOpenGlFunctions m_gl;
    const TOpenGlShaderTexts& m_texts;
    const std::string m_shaderVersion;
    const bool m_twoPasses;
    const i32 m_width;
    const i32 m_height;
    // The side of the picture's texture.
    const i32 m_side;
    GLuint m_array;
    GLuint m_corners;
    GLuint m_texture;
    GLuint m_framebuffer;
    GLuint m_target;
    i32 m_targetWidth;
    i32 m_targetHeight;
    std::vector<TProgram> m_programs;
};

TShaderDrawing::TShaderDrawing(const TOpenGlFunctions& gl, const TOpenGlShaderTexts& texts,
                               const std::string& shaderVersion, i32 version, i32 width,
                               i32 height, bool trueColor)
    : m_gl(gl), m_texts(texts), m_shaderVersion(shaderVersion), m_twoPasses(version >= OPENGL_VERSION_3_0),
      m_width(width), m_height(height), m_side(PowerOfTwo(width > height ? width : height)),
      m_array(NO_OPENGL_OBJECT), m_corners(NO_OPENGL_OBJECT), m_texture(NO_OPENGL_OBJECT),
      m_framebuffer(NO_OPENGL_OBJECT), m_target(NO_OPENGL_OBJECT), m_targetWidth(0),
      m_targetHeight(0)
{
    const float right = static_cast<float>(width) / m_side;
    const float bottom = static_cast<float>(height) / m_side;
    const float corners[CORNER_COUNT][ATTRIBUTE_COUNT * ATTRIBUTE_NUMBERS] = {
        // across, up, and the place in the texture
        {-1.0f, 1.0f, 0.0f, 0.0f},    {1.0f, 1.0f, right, 0.0f},
        {1.0f, -1.0f, right, bottom}, {-1.0f, -1.0f, 0.0f, bottom},
        {-1.0f, 1.0f, 0.0f, 1.0f},    {1.0f, 1.0f, 1.0f, 1.0f},
        {1.0f, -1.0f, 1.0f, 0.0f},    {-1.0f, -1.0f, 0.0f, 0.0f}
    };
    if (m_twoPasses) {
        m_gl.GenVertexArrays(1, &m_array);
        m_gl.BindVertexArray(m_array);
    }
    m_gl.GenBuffers(1, &m_corners);
    m_gl.BindBuffer(GL_ARRAY_BUFFER, m_corners);
    m_gl.BufferData(GL_ARRAY_BUFFER, sizeof(corners), corners, GL_STATIC_DRAW);
    m_gl.EnableVertexAttribArray(ATTRIBUTE_PLACE);
    m_gl.VertexAttribPointer(ATTRIBUTE_PLACE, ATTRIBUTE_NUMBERS, GL_FLOAT, GL_FALSE,
                             sizeof(corners[0]), NULL);
    m_gl.EnableVertexAttribArray(ATTRIBUTE_TEXTURE_PLACE);
    m_gl.VertexAttribPointer(ATTRIBUTE_TEXTURE_PLACE, ATTRIBUTE_NUMBERS, GL_FLOAT, GL_FALSE,
                             sizeof(corners[0]),
                             reinterpret_cast<const GLvoid*>(ATTRIBUTE_NUMBERS * sizeof(float)));

    m_gl.ActiveTexture(GL_TEXTURE0 + TEXTURE_UNIT);
    glGenTextures(1, &m_texture);
    glBindTexture(GL_TEXTURE_2D, m_texture);
    SetTextureEdges(GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_BASE_LEVEL, FULL_SIZE_LEVEL);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAX_LEVEL, FULL_SIZE_LEVEL);
    const std::vector<u32> black(static_cast<size_t>(m_side) * m_side);
    glTexImage2D(GL_TEXTURE_2D, FULL_SIZE_LEVEL, trueColor ? GL_RGBA : GL_RGB, m_side, m_side,
                 NO_TEXTURE_BORDER, FormatOf(trueColor), TypeOf(trueColor), &black[0]);
}

TShaderDrawing::~TShaderDrawing()
{
    m_gl.UseProgram(NO_OPENGL_OBJECT);
    for (size_t i = 0; i < m_programs.size(); ++i) {
        if (m_programs[i].name)
            m_gl.DeleteProgram(m_programs[i].name);
    }
    if (m_target)
        glDeleteTextures(1, &m_target);
    glDeleteTextures(1, &m_texture);
    m_gl.DeleteBuffers(1, &m_corners);
    if (m_twoPasses) {
        if (m_framebuffer)
            m_gl.DeleteFramebuffers(1, &m_framebuffer);
        m_gl.DeleteVertexArrays(1, &m_array);
    }
}

// A filter whose program the driver refuses is drawn as another one. The
// driver's own words are for whoever looks why.
void ReportRefused(const char* what, const char* reason)
{
    OutputDebugStringA(reason);
#if HOMM3_TEST_DRIVER
    TestDriverFault(what, reason);
#else
    (void)what;
#endif
}

GLuint TShaderDrawing::Compile(GLenum type, const std::string& text)
{
    const GLuint shader = m_gl.CreateShader(type);
    const char* const start = text.c_str();
    m_gl.ShaderSource(shader, 1, &start, NULL);
    m_gl.CompileShader(shader);
    GLint compiled = GL_FALSE;
    m_gl.GetShaderiv(shader, GL_COMPILE_STATUS, &compiled);
    if (compiled)
        return shader;
    char log[1024];
    GLsizei length = 0;
    m_gl.GetShaderInfoLog(shader, sizeof(log) - 1, &length, log);
    log[length] = '\0';
    ReportRefused("the OpenGL driver does not compile a filter's program", log);
    m_gl.DeleteShader(shader);
    return NO_OPENGL_OBJECT;
}

size_t TShaderDrawing::FindProgram(EOpenGlShader shader, i32 controls)
{
    for (size_t i = 0; i < m_programs.size(); ++i) {
        if (m_programs[i].shader == shader && m_programs[i].controls == controls)
            return i;
    }

    TProgram program;
    memset(&program, 0, sizeof(program));
    program.shader = shader;
    program.controls = controls;
    if (m_texts.Has(shader)) {
        std::string start = m_shaderVersion;
        for (i32 control = 0; control < CONTROL_COUNT; ++control) {
            if (controls & (1 << control))
                start = start + "#define " + kControlNames[control] + "\n";
        }
        const GLuint vertex = Compile(GL_VERTEX_SHADER, start + TOpenGlShaderTexts::VertexText());
        const GLuint fragment = Compile(GL_FRAGMENT_SHADER, start + m_texts.FragmentText(shader));
        if (vertex && fragment) {
            const GLuint name = m_gl.CreateProgram();
            m_gl.BindAttribLocation(name, ATTRIBUTE_PLACE, "vCoord");
            m_gl.BindAttribLocation(name, ATTRIBUTE_TEXTURE_PLACE, "vTex");
            m_gl.AttachShader(name, vertex);
            m_gl.AttachShader(name, fragment);
            m_gl.LinkProgram(name);
            GLint linked = GL_FALSE;
            m_gl.GetProgramiv(name, GL_LINK_STATUS, &linked);
            if (linked) {
                program.name = name;
                program.texSize = m_gl.GetUniformLocation(name, "texSize");
                program.dstSize = m_gl.GetUniformLocation(name, "dstSize");
                program.coefs = m_gl.GetUniformLocation(name, "coefs");
                program.satHue = m_gl.GetUniformLocation(name, "satHue");
                program.inLeft = m_gl.GetUniformLocation(name, "in_left");
                program.inRight = m_gl.GetUniformLocation(name, "in_right");
                program.gamma = m_gl.GetUniformLocation(name, "gamma");
                program.outLeft = m_gl.GetUniformLocation(name, "out_left");
                program.outRight = m_gl.GetUniformLocation(name, "out_right");
                m_gl.UseProgram(name);
                m_gl.Uniform1i(m_gl.GetUniformLocation(name, "tex01"), TEXTURE_UNIT);
            } else {
                ReportRefused("the OpenGL driver does not link a filter's program", "");
                m_gl.DeleteProgram(name);
            }
        }
        // A program keeps its shaders as long as it needs them.
        if (vertex)
            m_gl.DeleteShader(vertex);
        if (fragment)
            m_gl.DeleteShader(fragment);
    }
    m_programs.push_back(program);
    return m_programs.size() - 1;
}

bool TShaderDrawing::PrepareTarget(i32 width, i32 height)
{
    if (!m_target) {
        glGenTextures(1, &m_target);
        glBindTexture(GL_TEXTURE_2D, m_target);
        SetTextureEdges(GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_BASE_LEVEL, FULL_SIZE_LEVEL);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAX_LEVEL, FULL_SIZE_LEVEL);
        m_gl.GenFramebuffers(1, &m_framebuffer);
    }
    m_gl.BindFramebuffer(GL_FRAMEBUFFER, m_framebuffer);
    if (m_targetWidth == width && m_targetHeight == height)
        return true;
    glBindTexture(GL_TEXTURE_2D, m_target);
    glTexImage2D(GL_TEXTURE_2D, FULL_SIZE_LEVEL, GL_RGBA, width, height, NO_TEXTURE_BORDER,
                 GL_RGBA, GL_UNSIGNED_BYTE, NULL);
    m_gl.FramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, m_target,
                              FULL_SIZE_LEVEL);
    if (m_gl.CheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE) {
        m_targetWidth = m_targetHeight = 0;
        m_gl.BindFramebuffer(GL_FRAMEBUFFER, OPENGL_WINDOW_FRAMEBUFFER);
        return false;
    }
    m_targetWidth = width;
    m_targetHeight = height;
    return true;
}

void TShaderDrawing::SetSizes(const TProgram& program, i32 texWidth, i32 texHeight, i32 dstWidth,
                              i32 dstHeight)
{
    m_gl.Uniform2f(program.texSize, static_cast<float>(texWidth), static_cast<float>(texHeight));
    m_gl.Uniform2f(program.dstSize, static_cast<float>(dstWidth), static_cast<float>(dstHeight));
}

void TShaderDrawing::SetChannels(GLint location, const float* values)
{
    m_gl.Uniform4f(location, values[TOpenGlColors::CHANNEL_RED],
                   values[TOpenGlColors::CHANNEL_GREEN], values[TOpenGlColors::CHANNEL_BLUE],
                   values[TOpenGlColors::CHANNEL_ALL]);
}

void TShaderDrawing::SetColors(const TProgram& program, const TOpenGlColors& colors)
{
    // On either side of the neutral hue the way along the spline goes from 0
    // to 1, so that each end of the slider has the channels change places.
    // (The HD mod gives an angle, -pi to pi, instead, and the least step to
    // the left turns every colour.)
    const float way = colors.hue * 2.0f - (colors.hue < OPENGL_COLOR_NEUTRAL ? 0.0f : 1.0f);
    // Of base 2: a saturation of 0.5 gives 1, the colours as they are, and
    // one of 1 gives 3.
    const double logarithmOf3 = 1.584962500721156;
    m_gl.Uniform2f(program.satHue,
                   static_cast<float>(pow(colors.saturation * 2.0, logarithmOf3)),
                   way);
    SetChannels(program.inLeft, colors.inputLeft);
    SetChannels(program.inRight, colors.inputRight);
    float exponents[TOpenGlColors::CHANNEL_COUNT];
    for (i32 channel = 0; channel < TOpenGlColors::CHANNEL_COUNT; ++channel)
        exponents[channel] = GammaExponent(colors.gamma[channel]);
    SetChannels(program.gamma, exponents);
    SetChannels(program.outLeft, colors.outputLeft);
    SetChannels(program.outRight, colors.outputRight);
}

bool TShaderDrawing::DrawFiltered(EOpenGlFilter filter, const TOpenGlFrame& frame)
{
    const TOpenGlPasses& passes = OpenGlPasses(filter);
    const bool twice = passes.first != NO_OPENGL_PASS;
    if (twice && !m_twoPasses)
        return false;
    // Both are looked up before either is used: building one can move the
    // others. Without a first pass its index is not read.
    const size_t firstIndex = twice ? FindProgram(passes.first, CONTROLS_NONE) : 0;
    const size_t lastIndex = FindProgram(passes.last, ColorControls(frame.colors));
    const TProgram& last = m_programs[lastIndex];
    if (!last.name)
        return false;

    const i32 width = frame.place.right - frame.place.left;
    const i32 height = frame.place.bottom - frame.place.top;
    i32 texWidth = m_side;
    i32 texHeight = m_side;
    if (twice) {
        const TProgram& first = m_programs[firstIndex];
        const i32 targetWidth = passes.firstDoubles ? m_width * 2 : width;
        const i32 targetHeight = passes.firstDoubles ? m_height * 2 : height;
        if (!first.name || !PrepareTarget(targetWidth, targetHeight))
            return false;
        glViewport(0, 0, targetWidth, targetHeight);
        m_gl.UseProgram(first.name);
        // The whole texture as it would be drawn.
        SetSizes(first, m_side, m_side, targetWidth * m_side / m_width,
                 targetHeight * m_side / m_height);
        glBindTexture(GL_TEXTURE_2D, m_texture);
        SetTextureSmooth(passes.smooth);
        glDrawArrays(GL_TRIANGLE_FAN, PICTURE_CORNERS, CORNERS);
        m_gl.BindFramebuffer(GL_FRAMEBUFFER, OPENGL_WINDOW_FRAMEBUFFER);
        if (filter == OPENGL_FILTER_BSA_SHARPEN) {
            // The pixels of the window.
            texWidth = width;
            texHeight = height;
        }
        // RCAS compares pixels a step apart that is not one of the
        // window's: as in the HD edition it is the first pass's picture
        // over the side of the game picture's texture.
    }

    StartWindow(frame);
    m_gl.UseProgram(last.name);
    SetSizes(last, texWidth, texHeight, width, height);
    m_gl.Uniform2f(last.coefs, passes.strength, passes.secondStrength);
    SetColors(last, frame.colors);
    glBindTexture(GL_TEXTURE_2D, twice ? m_target : m_texture);
    SetTextureSmooth(passes.smooth);
    glDrawArrays(GL_TRIANGLE_FAN, twice ? SECOND_PASS_CORNERS : PICTURE_CORNERS, CORNERS);
    return true;
}

void TShaderDrawing::Draw(const TOpenGlFrame& frame)
{
    if (frame.firstRow < frame.endRow) {
        const GLenum format = FormatOf(frame.picture.trueColor);
        const GLenum type = TypeOf(frame.picture.trueColor);
        const RECT whole = {0, 0, m_width, m_height};
        glBindTexture(GL_TEXTURE_2D, m_texture);
        CopyRows(frame.picture, 0, 0, m_width, frame.firstRow, frame.endRow, format, type);
        RepeatEdges(frame.picture, whole, m_side, frame.firstRow, frame.endRow, format, type);
    }
    // A filter the driver does not take is replaced as one that is too new
    // for it.
    if (!DrawFiltered(frame.filter, frame) && !DrawFiltered(OPENGL_FILTER_HERMITE, frame))
        DrawFiltered(OPENGL_FILTER_LINEAR, frame);
}
}

TOpenGlDrawing* NewFixedOpenGlDrawing(i32 version, i32 width, i32 height, bool trueColor)
{
    return new TFixedDrawing(version, width, height, trueColor);
}

TOpenGlDrawing* NewShaderOpenGlDrawing(const TOpenGlFunctions& gl, const TOpenGlShaderTexts& texts,
                                       const std::string& shaderVersion, i32 version, i32 width,
                                       i32 height, bool trueColor)
{
    TShaderDrawing* drawing
        = new TShaderDrawing(gl, texts, shaderVersion, version, width, height, trueColor);
    if (drawing->Works())
        return drawing;
    delete drawing;
    return NULL;
}
