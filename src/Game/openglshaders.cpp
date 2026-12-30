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

// Many colours lie, on paper, exactly between two the display can show, and
// the last bit of the sum decides which one it gets. So the programs from
// here on add and multiply in the order of the HD edition's.

// Each pixel against the four beside it: 1 + 4 s of itself less s of each.
const char* const kSharpen[] = {
    "vec3 Filtered()",
    "{",
    "    vec2 pixel = 1.0 / texSize;",
    "    float beside = -coefs.x;",
    "    vec3 color = SAMPLE(tex01, fTex + vec2(0.0, pixel.y)).rgb * beside;",
    "    color = color + SAMPLE(tex01, fTex - vec2(pixel.x, 0.0)).rgb * beside;",
    "    color = color + SAMPLE(tex01, fTex).rgb * (coefs.x * 4.0 + 1.0);",
    "    color = color + SAMPLE(tex01, fTex + vec2(pixel.x, 0.0)).rgb * beside;",
    "    color = color + SAMPLE(tex01, fTex - vec2(0.0, pixel.y)).rgb * beside;",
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
    "    return SAMPLE(tex01, (first + 0.5 + way) / texSize).rgb;",
    "}",
};

// 4 x 4 pixels with the weights of a Catmull-Rom spline.
const char* const kCubic[] = {
    "vec4 Weights(float way)",
    "{",
    "    float square = way * way;",
    "    vec4 powers = vec4(1.0, way, square, square * way);",
    "    return vec4(dot(powers, vec4(0.0, -0.5, 1.0, -0.5)),",
    "                dot(powers, vec4(1.0, 0.0, -2.5, 1.5)),",
    "                dot(powers, vec4(0.0, 0.5, 2.0, -1.5)),",
    "                dot(powers, vec4(0.0, 0.0, -0.5, 0.5)));",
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
// distance d; the weights of a row and of a column are divided by their
// sums. The six pixels across or down fall into two threes, each with two
// pixels from one to the next, which are weighed and added together:
//
//     pixel   -2   -1    0  | 1    2    3      | the place, way after 0
//     three    a    b    a  | b    a    b
//
// Weights is given half the distance of the middle one plus a half.
const char* const kLanczos[] = {
    "vec3 Weights(float middle)",
    "{",
    "    vec3 angle = 6.283185307179586 * vec3(middle - 1.5, middle - 0.5, middle + 0.5);",
    "    angle = max(abs(angle), 0.00001);",
    "    return sin(angle) * sin(angle / 3.0) / (angle * angle);",
    "}",
    "vec3 Three(vec3 columns, float row, vec3 weights)",
    "{",
    "    return SAMPLE(tex01, vec2(columns.x, row)).rgb * weights.x",
    "        + SAMPLE(tex01, vec2(columns.y, row)).rgb * weights.y",
    "        + SAMPLE(tex01, vec2(columns.z, row)).rgb * weights.z;",
    "}",
    "vec2 pixel;",
    "vec3 columnsA, columnsB, acrossA, acrossB;",
    "vec3 Row(float row)",
    "{",
    "    return Three(columnsA, row, acrossA) + Three(columnsB, row, acrossB);",
    "}",
    "vec3 Filtered()",
    "{",
    "    pixel = 1.0 / texSize;",
    "    vec2 place = fTex + 0.5 * pixel;",
    "    vec2 way = fract(place / pixel);",
    "    acrossA = Weights(0.5 - 0.5 * way.x);",
    "    acrossB = Weights(1.0 - 0.5 * way.x);",
    "    vec3 downA = Weights(0.5 - 0.5 * way.y);",
    "    vec3 downB = Weights(1.0 - 0.5 * way.y);",
    "    vec3 one = vec3(1.0);",
    "    float acrossSum = dot(acrossA, one) + dot(acrossB, one);",
    "    float downSum = dot(downA, one) + dot(downB, one);",
    "    acrossA /= acrossSum;",
    "    acrossB /= acrossSum;",
    "    downA /= downSum;",
    "    downB /= downSum;",
    "    // The middle of pixel 0.",
    "    vec2 zero = (-0.5 - way) * pixel + place;",
    "    columnsA = zero.x + pixel.x * vec3(-2.0, 0.0, 2.0);",
    "    columnsB = zero.x + pixel.x * vec3(-1.0, 1.0, 3.0);",
    "    vec3 rowsA = zero.y + pixel.y * vec3(-2.0, 0.0, 2.0);",
    "    vec3 rowsB = zero.y + pixel.y * vec3(-1.0, 1.0, 3.0);",
    "    return Row(rowsA.x) * downA.x + Row(rowsA.y) * downA.y + Row(rowsA.z) * downA.z",
    "        + Row(rowsB.x) * downB.x + Row(rowsB.y) * downB.y + Row(rowsB.z) * downB.z;",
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
    "    return mix(a, b, 0.5);",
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
// FSR is exact there. Where it also calculates in another order,
// cmake/fsr1-hd.sed has changed the header.
const char* const kFsrExact[] = {
    "#ifndef A_STATIC",
    "#define A_STATIC",
    "#endif",
    "#define APrxLoRcpF1(a) (1.0 / (a))",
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
// pixel's whole number, so its picture lies half a pixel further up and
// left.
const char* const kEasuMain[] = {
    "void main()",
    "{",
    "    uvec4 con0;",
    "    uvec4 con1;",
    "    uvec4 con2;",
    "    uvec4 con3;",
    "    FsrEasuCon(con0, con1, con2, con3, texSize.x, texSize.y, texSize.x, texSize.y,",
    "               dstSize.x, dstSize.y);",
    "    vec3 color;",
    "    FsrEasuF(color, fTex * dstSize, con0, con1, con2, con3);",
    "    outColor = vec4(color, 1.0);",
    "}",
};

// RCAS sharpens a pixel against the four beside it. The header asks for
// them by their places, counted in steps of texSize.
const char* const kRcasStart[] = {
    "#define FSR_RCAS_F 1",
    "vec4 FsrRcasLoadF(vec2 pixel)",
    "{",
    "    return SAMPLE(tex01, pixel / texSize);",
    "}",
    "void FsrRcasInputF(inout float r, inout float g, inout float b) {}",
};

const char* const kRcasAt[] = {
    "vec3 RcasAt(vec2 place)",
    "{",
    "    uvec4 con;",
    "    FsrRcasCon(con, coefs.x);",
    "    vec3 color;",
    "    FsrRcasF(color.r, color.g, color.b, place * texSize, con);",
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
    "    float beside = -coefs.y;",
    "    return RcasAt(fTex + vec2(0.0, pixel.y)) * beside",
    "        + RcasAt(fTex - vec2(pixel.x, 0.0)) * beside",
    "        + RcasAt(fTex) * (coefs.y * 4.0 + 1.0)",
    "        + RcasAt(fTex + vec2(pixel.x, 0.0)) * beside",
    "        + RcasAt(fTex - vec2(0.0, pixel.y)) * beside;",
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
