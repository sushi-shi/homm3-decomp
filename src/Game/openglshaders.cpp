#include "platform.h"

#include "openglshaders.h"

#include "hdoptions.h"

// The fetched texts, as arrays of lines: g_2xSaIGlsl (cmake/2xsai-glsl.sed),
// and g_ffxA and g_ffxFsr1, AMD's ffx_a.h and ffx_fsr1.h with their licence.
#if HOMM3_HAS_2XSAI_GLSL
#include "2xsai_glsl.inc"
#endif
#if HOMM3_HAS_FSR1
#include "fsr1_glsl.inc"
#endif

// The texts below are arrays of lines too, because Visual C++ 6.0 takes no
// string longer than 2048 characters.
#define LINE_COUNT(lines) (sizeof(lines) / sizeof((lines)[0]))
#define ADD_LINES(text, lines) AddLines(text, lines, LINE_COUNT(lines))

namespace {
void AddLines(std::string& text, const char* const* lines, size_t count)
{
    for (size_t line = 0; line < count; ++line) {
        text += lines[line];
        text += '\n';
    }
}

// Places are given as -1..1 across and up the output.
const char* const kVertexText[] = {
    "#if __VERSION__ >= 130",
    "#define FROM_GAME in",
    "#define TO_FRAGMENT out",
    "#else",
    "#define FROM_GAME attribute",
    "#define TO_FRAGMENT varying",
    "#endif",
    "FROM_GAME vec4 vCoord;",
    "FROM_GAME vec2 vTex;",
    "TO_FRAGMENT vec2 fTex;",
    "void main()",
    "{",
    "    gl_Position = vCoord;",
    "    fTex = vTex;",
    "}",
};

const char* const kFragmentStart[] = {
    "#if __VERSION__ >= 130",
    "#define FROM_VERTEX in",
    "#define SAMPLE texture",
    "out vec4 outColor;",
    "#else",
    "#define FROM_VERTEX varying",
    "#define SAMPLE texture2D",
    "#define outColor gl_FragColor",
    "#endif",
    "uniform sampler2D tex01;",
    "uniform vec2 texSize;",
    "uniform vec2 dstSize;",
    "uniform vec2 coefs;",
    "FROM_VERTEX vec2 fTex;",
};

// The colour controls that are not neutral have their #define: LEV_HUE_L
// or LEV_HUE_R, LEV_SAT, and for the levels LEV_IN, LEV_GAMMA and LEV_OUT,
// with _RGB for one value a channel and _A for the one of all channels.
//
// The hue turns the channels round. Between one order of the channels and
// the next lies a Catmull-Rom spline; satHue.y is the way along it.
const char* const kColorControls[] = {
    "uniform vec2 satHue;",
    "uniform vec4 in_left;",
    "uniform vec4 in_right;",
    "uniform vec4 gamma;",
    "uniform vec4 out_left;",
    "uniform vec4 out_right;",
    "vec3 TurnHue(vec3 before, vec3 here, vec3 after, float way)",
    "{",
    "    return here + 0.5 * way * (after - before",
    "        + way * (before - 5.0 * here + 4.0 * after",
    "        + 3.0 * way * (here - after)));",
    "}",
    "vec3 AdjustColor(vec3 color)",
    "{",
    "#ifdef LEV_HUE_L",
    "    color = TurnHue(color.gbr, color.brg, color, satHue.y);",
    "#endif",
    "#ifdef LEV_HUE_R",
    "    color = TurnHue(color.brg, color, color.gbr, satHue.y);",
    "#endif",
    "#ifdef LEV_SAT",
    "    vec3 grey = vec3((color.r + color.g + color.b) / 3.0);",
    "    color = grey + satHue.x * (color - grey);",
    "#endif",
    "#ifdef LEV_IN_RGB",
    "    color = clamp((color - in_left.rgb) / (in_right.rgb - in_left.rgb), 0.0, 1.0);",
    "#endif",
    "#ifdef LEV_GAMMA_RGB",
    "    color = pow(color, gamma.rgb);",
    "#endif",
    "#ifdef LEV_OUT_RGB",
    "    color = clamp(out_left.rgb + color * (out_right.rgb - out_left.rgb), 0.0, 1.0);",
    "#endif",
    "#ifdef LEV_IN_A",
    "    color = clamp((color - in_left.a) / (in_right.a - in_left.a), 0.0, 1.0);",
    "#endif",
    "#ifdef LEV_GAMMA_A",
    "    color = pow(color, vec3(gamma.a));",
    "#endif",
    "#ifdef LEV_OUT_A",
    "    color = clamp(out_left.a + color * (out_right.a - out_left.a), 0.0, 1.0);",
    "#endif",
    "    return color;",
    "}",
};

const char* const kLastPassMain[] = {
    "void main()",
    "{",
    "    outColor = vec4(AdjustColor(Filtered()), 1.0);",
    "}",
};

// The nearest pixel or the four around the place, as the texture is set.
const char* const kPlain[] = {
    "vec3 Filtered()",
    "{",
    "    return SAMPLE(tex01, fTex).rgb;",
    "}",
};

// Each pixel against the four beside it: 1 + 4 s of itself less s of each.
const char* const kSharpen[] = {
    "vec3 Filtered()",
    "{",
    "    vec2 pixel = 1.0 / texSize;",
    "    vec3 beside = SAMPLE(tex01, fTex - vec2(pixel.x, 0.0)).rgb",
    "        + SAMPLE(tex01, fTex + vec2(pixel.x, 0.0)).rgb",
    "        + SAMPLE(tex01, fTex - vec2(0.0, pixel.y)).rgb",
    "        + SAMPLE(tex01, fTex + vec2(0.0, pixel.y)).rgb;",
    "    vec3 color = (1.0 + 4.0 * coefs.x) * SAMPLE(tex01, fTex).rgb - coefs.x * beside;",
    "    return clamp(color, 0.0, 1.0);",
    "}",
};

// The four pixels around the place, but the way between two of them is
// bent by 6 t^5 - 15 t^4 + 10 t^3, so that most of it stays near a pixel.
const char* const kHermite[] = {
    "vec3 Filtered()",
    "{",
    "    vec2 place = fTex * texSize - 0.5;",
    "    vec2 first = floor(place);",
    "    vec2 way = place - first;",
    "    way = way * way * way * (way * (way * 6.0 - 15.0) + 10.0);",
    "    return SAMPLE(tex01, (first + way + 0.5) / texSize).rgb;",
    "}",
};

// 4 x 4 pixels with the weights of a Catmull-Rom spline.
const char* const kCubic[] = {
    "vec4 Weights(float way)",
    "{",
    "    float square = way * way;",
    "    float cube = square * way;",
    "    return vec4(-0.5 * cube + square - 0.5 * way,",
    "                1.5 * cube - 2.5 * square + 1.0,",
    "                -1.5 * cube + 2.0 * square + 0.5 * way,",
    "                0.5 * cube - 0.5 * square);",
    "}",
    "vec3 Pixel(vec2 pixel)",
    "{",
    "    return SAMPLE(tex01, (pixel + 0.5) / texSize).rgb;",
    "}",
    "vec3 Row(vec2 first, vec4 weights)",
    "{",
    "    return Pixel(first) * weights.x + Pixel(first + vec2(1.0, 0.0)) * weights.y",
    "        + Pixel(first + vec2(2.0, 0.0)) * weights.z",
    "        + Pixel(first + vec2(3.0, 0.0)) * weights.w;",
    "}",
    "vec3 Filtered()",
    "{",
    "    vec2 place = fTex * texSize - 0.5;",
    "    vec2 first = floor(place);",
    "    vec4 across = Weights(place.x - first.x);",
    "    vec4 down = Weights(place.y - first.y);",
    "    first -= 1.0;",
    "    return Row(first, across) * down.x + Row(first + vec2(0.0, 1.0), across) * down.y",
    "        + Row(first + vec2(0.0, 2.0), across) * down.z",
    "        + Row(first + vec2(0.0, 3.0), across) * down.w;",
    "}",
};

// 6 x 6 pixels weighed by sin(pi d) sin(pi d / 3) / (pi d)^2 of their
// distance d. The weights of three pixels at a time.
const char* const kLanczos[] = {
    "vec3 Weights(vec3 distances)",
    "{",
    "    vec3 angle = max(abs(3.14159265 * distances), vec3(0.00001));",
    "    return sin(angle) * sin(angle / 3.0) / (angle * angle);",
    "}",
    "vec3 Pixel(vec2 pixel)",
    "{",
    "    return SAMPLE(tex01, (pixel + 0.5) / texSize).rgb;",
    "}",
    "vec3 Row(vec2 first, vec3 left, vec3 right)",
    "{",
    "    return Pixel(first) * left.x + Pixel(first + vec2(1.0, 0.0)) * left.y",
    "        + Pixel(first + vec2(2.0, 0.0)) * left.z",
    "        + Pixel(first + vec2(3.0, 0.0)) * right.x",
    "        + Pixel(first + vec2(4.0, 0.0)) * right.y",
    "        + Pixel(first + vec2(5.0, 0.0)) * right.z;",
    "}",
    "vec3 Filtered()",
    "{",
    "    vec2 place = fTex * texSize - 0.5;",
    "    vec2 first = floor(place);",
    "    vec2 way = place - first;",
    "    vec3 left = Weights(vec3(-2.0, -1.0, 0.0) - way.x);",
    "    vec3 right = Weights(vec3(1.0, 2.0, 3.0) - way.x);",
    "    vec3 above = Weights(vec3(-2.0, -1.0, 0.0) - way.y);",
    "    vec3 below = Weights(vec3(1.0, 2.0, 3.0) - way.y);",
    "    vec3 one = vec3(1.0);",
    "    float sum = (dot(left, one) + dot(right, one)) * (dot(above, one) + dot(below, one));",
    "    first -= 2.0;",
    "    vec3 color = Row(first, left, right) * above.x",
    "        + Row(first + vec2(0.0, 1.0), left, right) * above.y",
    "        + Row(first + vec2(0.0, 2.0), left, right) * above.z",
    "        + Row(first + vec2(0.0, 3.0), left, right) * below.x",
    "        + Row(first + vec2(0.0, 4.0), left, right) * below.y",
    "        + Row(first + vec2(0.0, 5.0), left, right) * below.z;",
    "    return color / sum;",
    "}",
};

#if HOMM3_HAS_2XSAI_GLSL
// Two colours count as one when their channels differ little, the
// differences squared and weighed by how bright the eye sees them.
const char* const k2xSaIStart[] = {
    "bool SameColor(vec3 a, vec3 b)",
    "{",
    "    vec3 apart = a - b;",
    "    return dot(apart * apart, vec3(0.299, 0.587, 0.114)) < 0.006151265;",
    "}",
    "vec3 INTERPOLATE(vec3 a, vec3 b)",
    "{",
    "    return 0.5 * (a + b);",
    "}",
    "vec3 Q_INTERPOLATE(vec3 a, vec3 b, vec3 c, vec3 d)",
    "{",
    "    return 0.25 * (a + b + c + d);",
    "}",
};

// The pixel A under the place becomes a block of four:
//
//     I E F J
//     G A B K         +-------+----------+
//     H C D L  ---->  | A     | product  |
//     M N O P         +-------+----------+
//                     | prod.1| product2 |
//                     +-------+----------+
const char* const k2xSaIMain[] = {
    "vec2 pixelA;",
    "vec3 Pixel(float x, float y)",
    "{",
    "    return SAMPLE(tex01, (pixelA + vec2(x, y) + 0.5) / texSize).rgb;",
    "}",
    "void main()",
    "{",
    "    vec2 place = fTex * texSize;",
    "    pixelA = floor(place);",
    "    vec2 part = place - pixelA;",
    "    vec3 colorA = Pixel(0.0, 0.0);",
    "    vec3 product;",
    "    vec3 product1;",
    "    vec3 product2;",
    "    DecideBlock(colorA, Pixel(1.0, 0.0), Pixel(0.0, 1.0), Pixel(1.0, 1.0),",
    "                Pixel(0.0, -1.0), Pixel(1.0, -1.0), Pixel(-1.0, 0.0), Pixel(-1.0, 1.0),",
    "                Pixel(-1.0, -1.0), Pixel(2.0, -1.0), Pixel(2.0, 0.0), Pixel(2.0, 1.0),",
    "                Pixel(-1.0, 2.0), Pixel(0.0, 2.0), Pixel(1.0, 2.0), Pixel(2.0, 2.0),",
    "                product, product1, product2);",
    "    vec3 above = part.x < 0.5 ? colorA : product;",
    "    vec3 below = part.x < 0.5 ? product1 : product2;",
    "    outColor = vec4(part.y < 0.5 ? above : below, 1.0);",
    "}",
};
#endif

#if HOMM3_HAS_FSR1
// AMD's headers use functions of GLSL 4.20, which older versions have as
// extensions. They must be asked for before anything else.
const char* const kFsrExtensions[] = {
    "#if __VERSION__ < 420",
    "#extension GL_ARB_shader_bit_encoding : enable",
    "#extension GL_ARB_gpu_shader5 : enable",
    "#extension GL_ARB_shading_language_packing : enable",
    "#endif",
    "#define A_GPU 1",
    "#define A_GLSL 1",
};

// The headers divide and take roots roughly, to be fast. The HD edition's
// FSR is exact there; a division by nothing gives 0 for 0.
const char* const kFsrExact[] = {
    "#ifndef A_STATIC",
    "#define A_STATIC",
    "#endif",
    "#define APrxLoRcpF1(a) (1.0 / max((a), 0.000001))",
    "#define APrxLoRsqF1(a) inversesqrt(a)",
    "#define APrxMedRcpF1(a) (1.0 / (a))",
};

// The header asks for one channel of the four pixels round a corner:
//
//     w z
//     x y
const char* const kEasuStart[] = {
    "#define FSR_EASU_F 1",
    "vec4 FourPixels(vec2 corner, vec3 channel)",
    "{",
    "    vec2 aside = 0.5 / texSize;",
    "    return vec4(dot(SAMPLE(tex01, corner + vec2(-aside.x, aside.y)).rgb, channel),",
    "                dot(SAMPLE(tex01, corner + aside).rgb, channel),",
    "                dot(SAMPLE(tex01, corner + vec2(aside.x, -aside.y)).rgb, channel),",
    "                dot(SAMPLE(tex01, corner - aside).rgb, channel));",
    "}",
    "vec4 FsrEasuRF(vec2 corner) { return FourPixels(corner, vec3(1.0, 0.0, 0.0)); }",
    "vec4 FsrEasuGF(vec2 corner) { return FourPixels(corner, vec3(0.0, 1.0, 0.0)); }",
    "vec4 FsrEasuBF(vec2 corner) { return FourPixels(corner, vec3(0.0, 0.0, 1.0)); }",
};

// The HD edition gives EASU the middle of each pixel where it expects the
// corner, so its picture lies half a pixel further up and left.
const char* const kEasuMain[] = {
    "void main()",
    "{",
    "    uvec4 con0;",
    "    uvec4 con1;",
    "    uvec4 con2;",
    "    uvec4 con3;",
    "    FsrEasuCon(con0, con1, con2, con3, texSize.x, texSize.y, texSize.x, texSize.y,",
    "               dstSize.x, dstSize.y);",
    "    vec4 scale = uintBitsToFloat(con0);",
    "    scale.zw += 0.5 * scale.xy;",
    "    con0 = floatBitsToUint(scale);",
    "    vec3 color;",
    "    FsrEasuF(color, uvec2(fTex * dstSize), con0, con1, con2, con3);",
    "    outColor = vec4(color, 1.0);",
    "}",
};

// RCAS sharpens a pixel against the four beside it. The header asks for
// them by the numbers of their columns and rows; those of the pixel itself
// are given as RCAS_PIXEL, and a step is one of texSize.
const char* const kRcasStart[] = {
    "#define FSR_RCAS_F 1",
    "#define RCAS_PIXEL 16",
    "vec2 rcasPlace;",
    "vec4 FsrRcasLoadF(ivec2 pixel)",
    "{",
    "    return SAMPLE(tex01, rcasPlace + vec2(pixel - ivec2(RCAS_PIXEL)) / texSize);",
    "}",
    "void FsrRcasInputF(inout float r, inout float g, inout float b) {}",
};

const char* const kRcasAt[] = {
    "vec3 RcasAt(vec2 place)",
    "{",
    "    uvec4 con;",
    "    FsrRcasCon(con, coefs.x);",
    "    rcasPlace = place;",
    "    vec3 color;",
    "    FsrRcasF(color.r, color.g, color.b, uvec2(RCAS_PIXEL), con);",
    "    return color;",
    "}",
};

const char* const kRcas[] = {
    "vec3 Filtered()",
    "{",
    "    return RcasAt(fTex);",
    "}",
};

// RCAS, and its picture sharpened once more against the pixels beside.
const char* const kRcasSharpen[] = {
    "vec3 Filtered()",
    "{",
    "    vec2 pixel = 1.0 / texSize;",
    "    vec3 beside = RcasAt(fTex - vec2(pixel.x, 0.0)) + RcasAt(fTex + vec2(pixel.x, 0.0))",
    "        + RcasAt(fTex - vec2(0.0, pixel.y)) + RcasAt(fTex + vec2(0.0, pixel.y));",
    "    return (1.0 + 4.0 * coefs.y) * RcasAt(fTex) - coefs.y * beside;",
    "}",
};
#endif

// The HD edition's own programs are resources of its OpenGL library. The
// library is only opened as a file with resources, never run.
std::string ReadHdProgram(HMODULE library, i32 id)
{
    const HRSRC resource = FindResourceA(library, MAKEINTRESOURCEA(id),
                                         MAKEINTRESOURCEA(10)); // RT_RCDATA
    if (!resource)
        return std::string();
    const HGLOBAL memory = LoadResource(library, resource);
    const char* text = memory ? static_cast<const char*>(LockResource(memory)) : NULL;
    if (!text)
        return std::string();
    return std::string(text, SizeofResource(library, resource));
}
}

void TOpenGlShaderTexts::Load()
{
    if (!gHDOptions.active)
        return;
    const HMODULE library = LoadLibraryExA(gHDOptions.DataPath("..\\HD_VGL2.dll").c_str(), NULL,
                                           LOAD_LIBRARY_AS_DATAFILE);
    if (!library)
        return;
    const i32 easuHeroic = 56;
    const i32 easuCustom = 57;
    const i32 rcasCustom = 58;
    m_easuHeroic = ReadHdProgram(library, easuHeroic);
    m_easuCustom = ReadHdProgram(library, easuCustom);
    m_rcasCustom = ReadHdProgram(library, rcasCustom);
    FreeLibrary(library);
}

bool TOpenGlShaderTexts::Has(EOpenGlShader shader) const
{
    switch (shader) {
    case OPENGL_SHADER_PLAIN:
    case OPENGL_SHADER_SHARPEN:
    case OPENGL_SHADER_HERMITE:
    case OPENGL_SHADER_CUBIC:
    case OPENGL_SHADER_LANCZOS:
        return true;
#if HOMM3_HAS_2XSAI_GLSL
    case OPENGL_SHADER_2XSAI:
        return true;
#endif
#if HOMM3_HAS_FSR1
    case OPENGL_SHADER_EASU:
    case OPENGL_SHADER_RCAS:
    case OPENGL_SHADER_RCAS_SHARPEN:
        return true;
#endif
    case OPENGL_SHADER_EASU_HEROIC:
        return !m_easuHeroic.empty();
    case OPENGL_SHADER_EASU_CUSTOM:
        return !m_easuCustom.empty();
    case OPENGL_SHADER_RCAS_CUSTOM:
        return !m_rcasCustom.empty();
    default:
        return false;
    }
}

std::string TOpenGlShaderTexts::VertexText()
{
    std::string text;
    ADD_LINES(text, kVertexText);
    return text;
}

std::string TOpenGlShaderTexts::FragmentText(EOpenGlShader shader) const
{
    std::string text;
    switch (shader) {
    case OPENGL_SHADER_EASU_HEROIC:
        return m_easuHeroic;
    case OPENGL_SHADER_EASU_CUSTOM:
        return m_easuCustom;
    case OPENGL_SHADER_RCAS_CUSTOM:
        return m_rcasCustom;
#if HOMM3_HAS_2XSAI_GLSL
    case OPENGL_SHADER_2XSAI:
        ADD_LINES(text, kFragmentStart);
        ADD_LINES(text, k2xSaIStart);
        ADD_LINES(text, g_2xSaIGlsl);
        ADD_LINES(text, k2xSaIMain);
        return text;
#endif
#if HOMM3_HAS_FSR1
    case OPENGL_SHADER_EASU:
        ADD_LINES(text, kFsrExtensions);
        ADD_LINES(text, kFragmentStart);
        ADD_LINES(text, g_ffxA);
        ADD_LINES(text, kFsrExact);
        ADD_LINES(text, kEasuStart);
        ADD_LINES(text, g_ffxFsr1);
        ADD_LINES(text, kEasuMain);
        return text;
    case OPENGL_SHADER_RCAS:
    case OPENGL_SHADER_RCAS_SHARPEN:
        ADD_LINES(text, kFsrExtensions);
        ADD_LINES(text, kFragmentStart);
        ADD_LINES(text, kColorControls);
        ADD_LINES(text, g_ffxA);
        ADD_LINES(text, kFsrExact);
        ADD_LINES(text, kRcasStart);
        ADD_LINES(text, g_ffxFsr1);
        ADD_LINES(text, kRcasAt);
        if (shader == OPENGL_SHADER_RCAS)
            ADD_LINES(text, kRcas);
        else
            ADD_LINES(text, kRcasSharpen);
        ADD_LINES(text, kLastPassMain);
        return text;
#endif
    default:
        break;
    }

    ADD_LINES(text, kFragmentStart);
    ADD_LINES(text, kColorControls);
    switch (shader) {
    case OPENGL_SHADER_SHARPEN:
        ADD_LINES(text, kSharpen);
        break;
    case OPENGL_SHADER_HERMITE:
        ADD_LINES(text, kHermite);
        break;
    case OPENGL_SHADER_CUBIC:
        ADD_LINES(text, kCubic);
        break;
    case OPENGL_SHADER_LANCZOS:
        ADD_LINES(text, kLanczos);
        break;
    default:
        ADD_LINES(text, kPlain);
        break;
    }
    ADD_LINES(text, kLastPassMain);
    return text;
}
