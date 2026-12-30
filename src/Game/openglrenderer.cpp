#include "platform.h"
#include <process.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <vector>

#include "openglrenderer.h"

#include "bitmap16.h"
#include "hdwindow.h"
#include "truecolor.h"

// A function of the context that is current. Some drivers answer a name
// they do not know with a small number instead of nothing.
template <class T>
static bool LoadFunction(T& function, const char* name)
{
    const intptr_t lowestAnswer = -1;
    const intptr_t highestAnswer = 3;
    const PROC address = wglGetProcAddress(name);
    const intptr_t number = reinterpret_cast<intptr_t>(address);
    if (number >= lowestAnswer && number <= highestAnswer) {
        function = NULL;
        return false;
    }
    function = reinterpret_cast<T>(address);
    return true;
}

namespace {
// The two numbers a version text begins with: 4 and 60 of "4.60 NVIDIA".
bool ReadVersion(const char* text, i32& major, i32& minor)
{
    if (!text)
        return false;
    return sscanf(text, "%d.%d", &major, &minor) == 2;
}

const char* GlString(GLenum name)
{
    const char* text = reinterpret_cast<const char*>(glGetString(name));
    return text ? text : "?";
}

// The pictures shown a second, over the last two seconds.
class TFrameCounter {
public:
    TFrameCounter() : m_times(MAX_FRAMES), m_first(0), m_count(0) {}
    void Clear() { m_count = 0; }
    // A frame is shown now.
    u32 Count()
    {
        const u32 now = timeGetTime();
        m_times[(m_first + m_count) % MAX_FRAMES] = now;
        if (m_count < MAX_FRAMES)
            ++m_count;
        else
            m_first = (m_first + 1) % MAX_FRAMES;
        while (now - m_times[m_first] > SPAN_MS) {
            m_first = (m_first + 1) % MAX_FRAMES;
            --m_count;
        }
        const u32 span = now - m_times[m_first];
        return span ? (m_count - 1) * MS_PER_SECOND / span : 0;
    }

private:
    enum { MS_PER_SECOND = 1000, SPAN_MS = 2 * MS_PER_SECOND, MAX_FRAMES = 20000 };
    std::vector<u32> m_times;
    u32 m_first;
    u32 m_count;
};

// The counter's digits, and the place of its first one in the picture.
enum {
    DIGIT_COUNT = 10,
    DIGIT_BARS = 7,
    DIGIT_WIDTH = 12,
    DIGIT_HEIGHT = 20,
    DIGIT_PITCH = 16,
    FRAME_RATE_X = 10,
    FRAME_RATE_Y = 10
};

// A digit drawn as on a pocket calculator, 12 x 20 pixels:
//
//      -0-
//     5   1
//      -6-
//     4   2
//      -3-
// The colour is a pixel of the picture's format, a 16-bit one in the low half.
// bars has a bit for each bar of the drawing, bit 0 for bar 0; places has
// each bar's left, top, right and bottom edge in the digit.
void DrawDigit(const TOpenGlPicture& picture, i32 left, i32 top, u32 digit, u32 color)
{
    static const u8 bars[DIGIT_COUNT] = {
        0x3f, 0x06, 0x5b, 0x4f, 0x66, 0x6d, 0x7d, 0x07, 0x7f, 0x6f
    };
    struct TBar {
        i32 left;
        i32 top;
        i32 right;
        i32 bottom;
    };
    static const TBar places[DIGIT_BARS] = {
        {1, 0, 11, 3}, {9, 1, 12, 10}, {9, 10, 12, 19}, {1, 17, 11, 20},
        {0, 10, 3, 19}, {0, 1, 3, 10}, {1, 8, 11, 11}
    };
    for (i32 bar = 0; bar < DIGIT_BARS; ++bar) {
        if (!(bars[digit] & (1 << bar)))
            continue;
        for (i32 y = places[bar].top; y < places[bar].bottom; ++y) {
            for (i32 x = places[bar].left; x < places[bar].right; ++x)
                memcpy(picture.At(left + x, top + y), &color, picture.PixelSize());
        }
    }
}

// The number at the picture's top left corner.
void DrawFrameRate(const TOpenGlPicture& picture, u32 framesPerSecond, bool benchmark)
{
    // White has all bits in either format, light blue a number in each.
    const u32 white = 0xffffff;
    const u32 lightBlue32 = 0x00ffff;
    const u32 lightBlue16 = 0x07ff;
    u32 color = white;
    if (benchmark)
        color = picture.trueColor ? lightBlue32 : lightBlue16;
    char digits[16];
    sprintf(digits, "%u", framesPerSecond);
    i32 x = FRAME_RATE_X;
    for (const char* digit = digits; *digit; ++digit) {
        if (x + DIGIT_WIDTH > picture.width || FRAME_RATE_Y + DIGIT_HEIGHT > picture.height)
            return;
        DrawDigit(picture, x, FRAME_RATE_Y, static_cast<u32>(*digit - '0'), color);
        x += DIGIT_PITCH;
    }
}
}

TOpenGlRenderer::TOpenGlRenderer()
    : m_window(NULL), m_width(0), m_height(0), m_context(NULL),
      m_driverVersion(OPENGL_VERSION_NONE), m_version(OPENGL_VERSION_NONE), m_coreProfile(false),
      m_thread(NULL), m_wake(NULL), m_firstRow(0), m_endRow(0), m_surfaceWidth(0),
      m_surfaceHeight(0), m_visible(true), m_changed(true), m_stopping(false), m_framesBegun(0),
      m_framesShown(0), m_frameRequested(0)
{
    memset(&m_gl, 0, sizeof(m_gl));
    memset(&m_picture, 0, sizeof(m_picture));
    SetRectEmpty(&m_place);
    InitializeCriticalSection(&m_lock);
}

TOpenGlRenderer::~TOpenGlRenderer()
{
    Close();
    DeleteCriticalSection(&m_lock);
}

// The context is made on the caller's thread, which owns the window, and
// handed to the thread that draws.
bool TOpenGlRenderer::Open(HWND window, i32 width, i32 height, const TOpenGlOptions& options)
{
    Close();
    m_window = window;
    m_width = width;
    m_height = height;
    m_options = options;
    HDC dc = GetDC(window);
    if (!dc)
        return false;
    const bool made = MakeContext(dc, options.renderer);
    wglMakeCurrent(NULL, NULL);
    ReleaseDC(window, dc);
    if (!made) {
        Close();
        return false;
    }
    m_texts.Load();

    m_picture.width = width;
    m_picture.height = height;
    m_picture.trueColor = TrueColorScreen();
    m_picture.bits = calloc(1, m_picture.Size());
    m_wake = CreateEventA(NULL, FALSE, FALSE, NULL);
    m_changed = true;
    m_stopping = false;
    m_firstRow = m_endRow = 0;
    if (m_picture.bits && m_wake) {
        unsigned id;
        m_thread = reinterpret_cast<HANDLE>(_beginthreadex(NULL, 0, ThreadMain, this, 0, &id));
    }
    if (!m_thread) {
        Close();
        return false;
    }
    return true;
}

void TOpenGlRenderer::Close()
{
    if (m_thread) {
        EnterCriticalSection(&m_lock);
        m_stopping = true;
        LeaveCriticalSection(&m_lock);
        SetEvent(m_wake);
        WaitForSingleObject(m_thread, INFINITE);
        CloseHandle(m_thread);
        m_thread = NULL;
    }
    if (m_wake) {
        CloseHandle(m_wake);
        m_wake = NULL;
    }
    if (m_context) {
        wglDeleteContext(m_context);
        m_context = NULL;
    }
    free(m_picture.bits);
    m_picture.bits = NULL;
}

// A context for the window, current on this thread afterwards.
bool TOpenGlRenderer::MakeContext(HDC dc, i32 renderer)
{
    // A window keeps its first pixel format for good.
    if (!GetPixelFormat(dc)) {
        PIXELFORMATDESCRIPTOR wanted;
        memset(&wanted, 0, sizeof(wanted));
        wanted.nSize = sizeof(wanted);
        wanted.nVersion = 1;
        wanted.dwFlags = PFD_DRAW_TO_WINDOW | PFD_SUPPORT_OPENGL | PFD_DOUBLEBUFFER
            | PFD_SWAP_EXCHANGE | PFD_DEPTH_DONTCARE;
        wanted.iPixelType = PFD_TYPE_RGBA;
        wanted.cColorBits = static_cast<BYTE>(GetDeviceCaps(dc, BITSPIXEL));
        const int format = ChoosePixelFormat(dc, &wanted);
        PIXELFORMATDESCRIPTOR given;
        memset(&given, 0, sizeof(given));
        // Fewer colours than RGB565 or a palette do not show the game.
        if (!format || !DescribePixelFormat(dc, format, sizeof(given), &given)
            || given.iPixelType != PFD_TYPE_RGBA || (given.dwFlags & PFD_NEED_PALETTE)
            || given.cRedBits < RED_BITS_565 || given.cGreenBits < GREEN_BITS_565
            || given.cBlueBits < BLUE_BITS_565 || !SetPixelFormat(dc, format, &given))
            return false;
    }

    m_context = wglCreateContext(dc);
    if (!m_context || !wglMakeCurrent(dc, m_context))
        return false;

    // The newest version of these that the driver has. 3.2 keeps the
    // functions of the versions before it, except under Wine on a Mac,
    // which has them only up to 2.1. 3.2 stands first and is left out
    // when the setting asks for an older one.
    static const i32 versions[] = {
        OPENGL_VERSION_3_2, OPENGL_VERSION_3_0, OPENGL_VERSION_2_0, OPENGL_VERSION_1_4
    };
    const i32 versionCount = sizeof(versions) / sizeof(versions[0]);
    m_coreProfile = false;
    TWglCreateContextAttribs createContext;
    if (LoadFunction(createContext, "wglCreateContextAttribsARB")) {
        const bool withVersion32
            = renderer == OPENGL_RENDERER_AUTO || renderer == OPENGL_RENDERER_3;
        for (i32 i = withVersion32 ? 0 : 1; i < versionCount; ++i) {
            const bool version32 = versions[i] == OPENGL_VERSION_3_2;
            const bool core = version32 && UnderWineOnMac();
            // Each a name and its value, and the end of the list.
            const i32 mostAttributes = 4;
            const int endOfAttributes = 0;
            int attributes[2 * mostAttributes + 1];
            i32 count = 0;
            attributes[count++] = WGL_CONTEXT_MAJOR_VERSION_ARB;
            attributes[count++] = versions[i] >> OPENGL_VERSION_MAJOR_SHIFT;
            attributes[count++] = WGL_CONTEXT_MINOR_VERSION_ARB;
            attributes[count++] = versions[i] & OPENGL_VERSION_MINOR_MASK;
            if (core) {
                attributes[count++] = WGL_CONTEXT_FLAGS_ARB;
                attributes[count++] = WGL_CONTEXT_FORWARD_COMPATIBLE_BIT_ARB;
            }
            if (version32) {
                attributes[count++] = WGL_CONTEXT_PROFILE_MASK_ARB;
                attributes[count++] = core ? WGL_CONTEXT_CORE_PROFILE_BIT_ARB
                                           : WGL_CONTEXT_COMPATIBILITY_PROFILE_BIT_ARB;
            }
            attributes[count] = endOfAttributes;
            const HGLRC newer = createContext(dc, NULL, attributes);
            if (!newer)
                continue;
            if (wglMakeCurrent(dc, newer)) {
                wglDeleteContext(m_context);
                m_context = newer;
                m_coreProfile = core;
                break;
            }
            wglDeleteContext(newer);
            if (!wglMakeCurrent(dc, m_context))
                return false;
        }
    }
    LoadFunctions();
    ReadVersions(renderer);
    return true;
}

void TOpenGlRenderer::LoadFunctions()
{
    memset(&m_gl, 0, sizeof(m_gl));
    LoadFunction(m_gl.ActiveTexture, "glActiveTexture");
    LoadFunction(m_gl.GenBuffers, "glGenBuffers");
    LoadFunction(m_gl.DeleteBuffers, "glDeleteBuffers");
    LoadFunction(m_gl.BindBuffer, "glBindBuffer");
    LoadFunction(m_gl.BufferData, "glBufferData");
    LoadFunction(m_gl.CreateShader, "glCreateShader");
    LoadFunction(m_gl.DeleteShader, "glDeleteShader");
    LoadFunction(m_gl.ShaderSource, "glShaderSource");
    LoadFunction(m_gl.CompileShader, "glCompileShader");
    LoadFunction(m_gl.GetShaderiv, "glGetShaderiv");
    LoadFunction(m_gl.GetShaderInfoLog, "glGetShaderInfoLog");
    LoadFunction(m_gl.CreateProgram, "glCreateProgram");
    LoadFunction(m_gl.DeleteProgram, "glDeleteProgram");
    LoadFunction(m_gl.AttachShader, "glAttachShader");
    LoadFunction(m_gl.BindAttribLocation, "glBindAttribLocation");
    LoadFunction(m_gl.LinkProgram, "glLinkProgram");
    LoadFunction(m_gl.GetProgramiv, "glGetProgramiv");
    LoadFunction(m_gl.UseProgram, "glUseProgram");
    LoadFunction(m_gl.GetUniformLocation, "glGetUniformLocation");
    LoadFunction(m_gl.Uniform1i, "glUniform1i");
    LoadFunction(m_gl.Uniform2f, "glUniform2f");
    LoadFunction(m_gl.Uniform4f, "glUniform4f");
    LoadFunction(m_gl.EnableVertexAttribArray, "glEnableVertexAttribArray");
    LoadFunction(m_gl.VertexAttribPointer, "glVertexAttribPointer");
    LoadFunction(m_gl.GenVertexArrays, "glGenVertexArrays");
    LoadFunction(m_gl.DeleteVertexArrays, "glDeleteVertexArrays");
    LoadFunction(m_gl.BindVertexArray, "glBindVertexArray");
    LoadFunction(m_gl.GenFramebuffers, "glGenFramebuffers");
    LoadFunction(m_gl.DeleteFramebuffers, "glDeleteFramebuffers");
    LoadFunction(m_gl.BindFramebuffer, "glBindFramebuffer");
    LoadFunction(m_gl.FramebufferTexture2D, "glFramebufferTexture2D");
    LoadFunction(m_gl.CheckFramebufferStatus, "glCheckFramebufferStatus");
    LoadFunction(m_gl.SwapInterval, "wglSwapIntervalEXT");
}

namespace {
bool HasVersion2(const TOpenGlFunctions& gl)
{
    return gl.ActiveTexture && gl.GenBuffers && gl.DeleteBuffers && gl.BindBuffer
        && gl.BufferData && gl.CreateShader && gl.DeleteShader && gl.ShaderSource
        && gl.CompileShader && gl.GetShaderiv && gl.GetShaderInfoLog && gl.CreateProgram
        && gl.DeleteProgram && gl.AttachShader && gl.BindAttribLocation && gl.LinkProgram
        && gl.GetProgramiv && gl.UseProgram && gl.GetUniformLocation && gl.Uniform1i
        && gl.Uniform2f && gl.Uniform4f && gl.EnableVertexAttribArray && gl.VertexAttribPointer;
}

bool HasVersion3(const TOpenGlFunctions& gl)
{
    return gl.GenVertexArrays && gl.DeleteVertexArrays && gl.BindVertexArray
        && gl.GenFramebuffers && gl.DeleteFramebuffers && gl.BindFramebuffer
        && gl.FramebufferTexture2D && gl.CheckFramebufferStatus;
}

// Versions of the shader language: the major number in hundreds and the
// minor one, 460 for 4.60.
enum EShaderVersion {
    // The driver did not tell.
    SHADER_VERSION_NONE = 0,
    SHADER_VERSION_1_10 = 110,
    SHADER_VERSION_1_30 = 130,
    SHADER_VERSION_1_50 = 150,
    SHADER_VERSION_4_60 = 460
};
const i32 SHADER_VERSION_MAJOR = 100;

// The version for the #version line, 1.10 to 4.60. A driver's own is taken
// from OpenGL 3 on, but not less than what that OpenGL comes with.
i32 ShaderVersion(i32 version)
{
    if (version < OPENGL_VERSION_3_0)
        return SHADER_VERSION_1_10;
    i32 major = 0;
    i32 minor = 0;
    i32 shaders = SHADER_VERSION_NONE;
    // A minor number of one digit counts tens: 4.6 is 460.
    if (ReadVersion(GlString(GL_SHADING_LANGUAGE_VERSION), major, minor))
        shaders = major * SHADER_VERSION_MAJOR + (minor < 10 ? minor * 10 : minor);
    if (shaders < SHADER_VERSION_1_30)
        shaders = SHADER_VERSION_1_30;
    if (version >= OPENGL_VERSION_3_2 && shaders < SHADER_VERSION_1_50)
        shaders = SHADER_VERSION_1_50;
    if (shaders > SHADER_VERSION_4_60)
        shaders = SHADER_VERSION_4_60;
    return shaders;
}
}

void TOpenGlRenderer::ReadVersions(i32 renderer)
{
    // 1.1, which every Windows has, when the driver's text gives no version.
    i32 major = 1;
    i32 minor = 1;
    ReadVersion(GlString(GL_VERSION), major, minor);
    m_driverVersion = (major << OPENGL_VERSION_MAJOR_SHIFT) | minor;
    // A version that lacks its functions, or cannot have the picture on
    // one texture with a power of two for its side, counts as an older one.
    if (m_driverVersion >= OPENGL_VERSION_3_0 && !HasVersion3(m_gl))
        m_driverVersion = OPENGL_VERSION_2_1;
    if (m_driverVersion >= OPENGL_VERSION_2_0 && !HasVersion2(m_gl))
        m_driverVersion = OPENGL_VERSION_1_4;
    GLint largest = 0;
    glGetIntegerv(GL_MAX_TEXTURE_SIZE, &largest);
    i32 side = 1;
    while (side < m_width || side < m_height)
        side *= 2;
    if (largest < side)
        m_driverVersion = OPENGL_VERSION_1_1;

    m_version = m_driverVersion;
    if (renderer == OPENGL_RENDERER_1 && m_version > OPENGL_VERSION_1_2)
        m_version = OPENGL_VERSION_1_2;
    else if (renderer == OPENGL_RENDERER_2 && m_version > OPENGL_VERSION_2_0)
        m_version = OPENGL_VERSION_2_0;

    char text[512];
    const i32 shaders = ShaderVersion(m_version);
    sprintf(text, "#version %d\n", shaders);
    m_shaderVersion = text;
    _snprintf(text, sizeof(text) - 1, "OpenGL %s%s\n%s\nDrawing with OpenGL %d.%d, GLSL %d.%02d",
              GlString(GL_VERSION), m_coreProfile ? " (core profile)" : "",
              GlString(GL_RENDERER), m_version >> OPENGL_VERSION_MAJOR_SHIFT,
              m_version & OPENGL_VERSION_MINOR_MASK, shaders / SHADER_VERSION_MAJOR,
              shaders % SHADER_VERSION_MAJOR);
    text[sizeof(text) - 1] = '\0';
    m_description = text;
}

EOpenGlFilter TOpenGlRenderer::LastFilter() const
{
    if (m_version < OPENGL_VERSION_1_1)
        return OPENGL_FILTER_NONE;
    if (m_version < OPENGL_VERSION_2_0)
        return OPENGL_FILTER_LINEAR;
    if (m_version < OPENGL_VERSION_3_0)
        return OPENGL_FILTER_LANCZOS;
    return OPENGL_FILTER_CUSTOM;
}

EOpenGlFilter TOpenGlRenderer::UsableFilter(i32 setting) const
{
    if (setting < OPENGL_FILTER_NONE || setting >= OPENGL_FILTER_COUNT)
        setting = OPENGL_FILTER_HERMITE;
    const EOpenGlFilter last = LastFilter();
    if (setting > last)
        return last == OPENGL_FILTER_LANCZOS ? OPENGL_FILTER_HERMITE : last;

    // FSR stands in for the two made from it, Hermite for any other.
    const EOpenGlFilter filter = static_cast<EOpenGlFilter>(setting);
    const EOpenGlFilter choices[] = {
        filter, filter > OPENGL_FILTER_FSR ? OPENGL_FILTER_FSR : filter
    };
    const i32 choiceCount = sizeof(choices) / sizeof(choices[0]);
    for (i32 choice = 0; choice < choiceCount; ++choice) {
        const TOpenGlPasses& passes = OpenGlPasses(choices[choice]);
        if ((passes.first == NO_OPENGL_PASS || m_texts.Has(passes.first))
            && m_texts.Has(passes.last))
            return choices[choice];
    }
    return OPENGL_FILTER_HERMITE;
}

void TOpenGlRenderer::Changed()
{
    m_changed = true;
    if (m_wake)
        SetEvent(m_wake);
}

void TOpenGlRenderer::Update(const Bitmap16Bit& picture, const RECT& rect)
{
    if (!m_thread)
        return;
    EnterCriticalSection(&m_lock);
    // GetMap steps by the size of the screen's pixels.
    const size_t rowSize = static_cast<size_t>(rect.right - rect.left) * m_picture.PixelSize();
    for (i32 y = rect.top; y < rect.bottom; ++y)
        memcpy(m_picture.At(rect.left, y), picture.GetMap(rect.left, y), rowSize);
    if (m_firstRow >= m_endRow) {
        m_firstRow = rect.top;
        m_endRow = rect.bottom;
    } else {
        if (rect.top < m_firstRow)
            m_firstRow = rect.top;
        if (rect.bottom > m_endRow)
            m_endRow = rect.bottom;
    }
    LeaveCriticalSection(&m_lock);
    SetEvent(m_wake);
}

void TOpenGlRenderer::SetView(i32 surfaceWidth, i32 surfaceHeight, const RECT& place)
{
    EnterCriticalSection(&m_lock);
    m_surfaceWidth = surfaceWidth;
    m_surfaceHeight = surfaceHeight;
    m_place = place;
    Changed();
    LeaveCriticalSection(&m_lock);
}

void TOpenGlRenderer::SetVisible(bool visible)
{
    EnterCriticalSection(&m_lock);
    m_visible = visible;
    Changed();
    LeaveCriticalSection(&m_lock);
}

void TOpenGlRenderer::SetOptions(const TOpenGlOptions& options)
{
    EnterCriticalSection(&m_lock);
    m_options = options;
    Changed();
    LeaveCriticalSection(&m_lock);
}

void TOpenGlRenderer::Redraw()
{
    if (m_wake)
        SetEvent(m_wake);
}

// A frame that has begun may have missed the last change, so the next one
// is asked for.
void TOpenGlRenderer::RequestFrame()
{
    EnterCriticalSection(&m_lock);
    m_frameRequested = m_framesBegun + 1;
    LeaveCriticalSection(&m_lock);
    Redraw();
}

bool TOpenGlRenderer::FrameShown()
{
    EnterCriticalSection(&m_lock);
    // The sign of the difference also holds when the counters wrap.
    const bool shown = static_cast<i32>(m_framesShown - m_frameRequested) >= 0;
    LeaveCriticalSection(&m_lock);
    return shown;
}

unsigned __stdcall TOpenGlRenderer::ThreadMain(void* renderer)
{
    static_cast<TOpenGlRenderer*>(renderer)->Run();
    return 0;
}

void TOpenGlRenderer::Run()
{
    HDC dc = GetDC(m_window);
    if (!dc)
        return;
    if (wglMakeCurrent(dc, m_context)) {
        DrawFrames(dc);
        wglMakeCurrent(NULL, NULL);
    }
    ReleaseDC(m_window, dc);
}

TOpenGlDrawing* TOpenGlRenderer::OpenDrawing()
{
    TOpenGlDrawing* drawing = NULL;
    // Graphics.OpenGL.Renderer 1 takes less from a newer driver, but still
    // draws with programs, as the HD edition does, so the colours apply.
    if (m_driverVersion >= OPENGL_VERSION_2_0)
        drawing = NewShaderOpenGlDrawing(m_gl, m_texts, m_shaderVersion, m_version, m_width,
                                         m_height, m_picture.trueColor);
    if (!drawing && !m_coreProfile)
        drawing = NewFixedOpenGlDrawing(m_driverVersion, m_width, m_height, m_picture.trueColor);
    return drawing;
}

void TOpenGlRenderer::DrawFrames(HDC dc)
{
    TOpenGlDrawing* drawing = OpenDrawing();
    if (!drawing)
        return;
    // The thread's own copy of the picture, so that the game can go on
    // drawing while this one is on its way to the graphics card.
    std::vector<u8> pixels(m_picture.Size());
    TFrameCounter counter;
    TOpenGlFrame frame;
    frame.picture = m_picture;
    frame.picture.bits = &pixels[0];
    TOpenGlOptions options;
    i32 vSync = OPENGL_VSYNC_OFF;
    if (m_gl.SwapInterval)
        m_gl.SwapInterval(vSync);
    // The frames shown since the view or the options changed, until both
    // buffers of the window have the picture.
    const i32 windowBuffers = 2;
    i32 shown = 0;

    for (;;) {
        EnterCriticalSection(&m_lock);
        const bool stopping = m_stopping;
        const bool visible = m_visible && m_surfaceWidth > 0 && m_surfaceHeight > 0
            && !IsRectEmpty(&m_place);
        if (!stopping && visible) {
            ++m_framesBegun;
            if (m_changed) {
                m_changed = false;
                shown = 0;
                options = m_options;
                frame.surfaceWidth = m_surfaceWidth;
                frame.surfaceHeight = m_surfaceHeight;
                frame.place = m_place;
            }
            // The counter is drawn over the copy, so it needs a new one.
            const bool whole = shown == 0 || options.showFps;
            frame.firstRow = whole ? 0 : m_firstRow;
            frame.endRow = whole ? m_height : m_endRow;
            if (frame.firstRow < frame.endRow) {
                memcpy(frame.picture.At(0, frame.firstRow), m_picture.At(0, frame.firstRow),
                       static_cast<size_t>(frame.endRow - frame.firstRow) * m_width
                           * m_picture.PixelSize());
            }
            m_firstRow = m_endRow = 0;
        }
        LeaveCriticalSection(&m_lock);
        if (stopping)
            break;
        if (!visible) {
            WaitForSingleObject(m_wake, INFINITE);
            continue;
        }

        if (shown == 0) {
            counter.Clear();
            frame.colors = options.colors;
            frame.filter = UsableFilter(options.filter);
            // A picture of the window's size is shown pixel for pixel.
            if (frame.place.right - frame.place.left == m_width
                && frame.place.bottom - frame.place.top == m_height)
                frame.filter = OPENGL_FILTER_NONE;
            if (m_gl.SwapInterval && options.vSync != vSync) {
                vSync = options.vSync;
                m_gl.SwapInterval(vSync);
            }
        }
        if (options.showFps)
            DrawFrameRate(frame.picture, counter.Count(), options.benchmark);
        drawing->Draw(frame);
        SwapBuffers(dc);
        EnterCriticalSection(&m_lock);
        m_framesShown = m_framesBegun;
        LeaveCriticalSection(&m_lock);
        if (shown < windowBuffers)
            ++shown;
        if (shown == windowBuffers && !options.benchmark)
            WaitForSingleObject(m_wake, INFINITE);
    }
    delete drawing;
}
