#ifndef HOMM3_OPENGL_H
#define HOMM3_OPENGL_H

#include "fixed_ints.h"
#include "platform.h"
#include <gl/gl.h>

// gl.h describes OpenGL 1.1, whose functions opengl32.dll exports. This is
// what the game uses of the versions after it: the names of the values,
// and the functions, which only the driver has and which are asked for by
// name once a context exists.

// The versions the game asks for: the major number in the high byte, the
// minor one in the low byte.
enum EOpenGlVersion {
    // No context yet.
    OPENGL_VERSION_NONE = 0,
    OPENGL_VERSION_1_1 = 0x101,
    OPENGL_VERSION_1_2 = 0x102,
    OPENGL_VERSION_1_4 = 0x104,
    OPENGL_VERSION_2_0 = 0x200,
    OPENGL_VERSION_2_1 = 0x201,
    OPENGL_VERSION_3_0 = 0x300,
    OPENGL_VERSION_3_2 = 0x302
};
enum { OPENGL_VERSION_MAJOR_SHIFT = 8, OPENGL_VERSION_MINOR_MASK = 0xff };

// OpenGL numbers its textures, buffers, shaders, programs and framebuffers
// from 1 on. 0 is none of them, and as a framebuffer the window itself.
const GLuint NO_OPENGL_OBJECT = 0;
const GLuint OPENGL_WINDOW_FRAMEBUFFER = 0;

#ifndef GL_VERSION_1_2
#define GL_CLAMP_TO_EDGE 0x812F
#define GL_TEXTURE_BASE_LEVEL 0x813C
#define GL_TEXTURE_MAX_LEVEL 0x813D
#define GL_UNSIGNED_SHORT_5_6_5 0x8363
#endif
#ifndef GL_VERSION_1_3
#define GL_TEXTURE0 0x84C0
#endif
#ifndef GL_VERSION_1_5
#define GL_ARRAY_BUFFER 0x8892
#define GL_STATIC_DRAW 0x88E4
#endif
#ifndef GL_VERSION_2_0
#define GL_FRAGMENT_SHADER 0x8B30
#define GL_VERTEX_SHADER 0x8B31
#define GL_COMPILE_STATUS 0x8B81
#define GL_LINK_STATUS 0x8B82
#define GL_SHADING_LANGUAGE_VERSION 0x8B8C
#endif
#ifndef GL_VERSION_3_0
#define GL_FRAMEBUFFER_COMPLETE 0x8CD5
#define GL_COLOR_ATTACHMENT0 0x8CE0
#define GL_FRAMEBUFFER 0x8D40
#endif

// WGL_ARB_create_context and WGL_ARB_create_context_profile.
#define WGL_CONTEXT_MAJOR_VERSION_ARB 0x2091
#define WGL_CONTEXT_MINOR_VERSION_ARB 0x2092
#define WGL_CONTEXT_FLAGS_ARB 0x2094
#define WGL_CONTEXT_PROFILE_MASK_ARB 0x9126
#define WGL_CONTEXT_FORWARD_COMPATIBLE_BIT_ARB 0x0002
#define WGL_CONTEXT_CORE_PROFILE_BIT_ARB 0x0001
#define WGL_CONTEXT_COMPATIBILITY_PROFILE_BIT_ARB 0x0002

typedef HGLRC(WINAPI* TWglCreateContextAttribs)(HDC dc, HGLRC share, const int* attributes);
typedef BOOL(WINAPI* TWglSwapInterval)(int interval);

struct TOpenGlFunctions {
    // 1.3
    void(APIENTRY* ActiveTexture)(GLenum texture);
    // 1.5
    void(APIENTRY* GenBuffers)(GLsizei count, GLuint* buffers);
    void(APIENTRY* DeleteBuffers)(GLsizei count, const GLuint* buffers);
    void(APIENTRY* BindBuffer)(GLenum target, GLuint buffer);
    void(APIENTRY* BufferData)(GLenum target, ptrdiff_t size, const GLvoid* data, GLenum usage);
    // 2.0
    GLuint(APIENTRY* CreateShader)(GLenum type);
    void(APIENTRY* DeleteShader)(GLuint shader);
    void(APIENTRY* ShaderSource)(GLuint shader, GLsizei count, const char* const* texts,
                                 const GLint* lengths);
    void(APIENTRY* CompileShader)(GLuint shader);
    void(APIENTRY* GetShaderiv)(GLuint shader, GLenum name, GLint* value);
    void(APIENTRY* GetShaderInfoLog)(GLuint shader, GLsizei size, GLsizei* length, char* text);
    GLuint(APIENTRY* CreateProgram)();
    void(APIENTRY* DeleteProgram)(GLuint program);
    void(APIENTRY* AttachShader)(GLuint program, GLuint shader);
    void(APIENTRY* BindAttribLocation)(GLuint program, GLuint index, const char* name);
    void(APIENTRY* LinkProgram)(GLuint program);
    void(APIENTRY* GetProgramiv)(GLuint program, GLenum name, GLint* value);
    void(APIENTRY* UseProgram)(GLuint program);
    GLint(APIENTRY* GetUniformLocation)(GLuint program, const char* name);
    void(APIENTRY* Uniform1i)(GLint location, GLint x);
    void(APIENTRY* Uniform2f)(GLint location, GLfloat x, GLfloat y);
    void(APIENTRY* Uniform4f)(GLint location, GLfloat x, GLfloat y, GLfloat z, GLfloat w);
    void(APIENTRY* EnableVertexAttribArray)(GLuint index);
    void(APIENTRY* VertexAttribPointer)(GLuint index, GLint size, GLenum type,
                                        GLboolean normalized, GLsizei stride,
                                        const GLvoid* pointer);
    // 3.0
    void(APIENTRY* GenVertexArrays)(GLsizei count, GLuint* arrays);
    void(APIENTRY* DeleteVertexArrays)(GLsizei count, const GLuint* arrays);
    void(APIENTRY* BindVertexArray)(GLuint array);
    void(APIENTRY* GenFramebuffers)(GLsizei count, GLuint* framebuffers);
    void(APIENTRY* DeleteFramebuffers)(GLsizei count, const GLuint* framebuffers);
    void(APIENTRY* BindFramebuffer)(GLenum target, GLuint framebuffer);
    void(APIENTRY* FramebufferTexture2D)(GLenum target, GLenum attachment, GLenum textureTarget,
                                         GLuint texture, GLint level);
    GLenum(APIENTRY* CheckFramebufferStatus)(GLenum target);
    // WGL_EXT_swap_control
    TWglSwapInterval SwapInterval;
};

#endif
