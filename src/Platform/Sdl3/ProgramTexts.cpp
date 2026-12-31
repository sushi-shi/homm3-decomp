// The programs' texts (ProgramTexts.h), in GLSL 1.50 and later.
#include "ProgramTexts.h"

#include "../Host.h"
#include "Platform/File.h"

#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <vector>

// The fetched texts, as arrays of lines: g_2xSaIGlsl (cmake/2xsai-glsl.sed),
// and g_ffxA and g_ffxFsr1, AMD's ffx_a.h and ffx_fsr1.h with their licence.
#if HOMM3_HAS_2XSAI_GLSL
#include "2xsai_glsl.inc"
#endif
#if HOMM3_HAS_FSR1
#include "fsr1_glsl.inc"
#endif

namespace platform::window {
namespace {

#if HOMM3_HAS_2XSAI_GLSL || HOMM3_HAS_FSR1
template <std::size_t kCount>
std::string joined(const char* const (&lines)[kCount])
{
    std::string text;
    for (const char* line : lines) {
        text += line;
        text += '\n';
    }
    return text;
}
#endif

// Places are given as -1..1 across and up the output.
const char kVertexText[] = R"glsl(
in vec4 vCoord;
in vec2 vTex;
out vec2 fTex;
void main()
{
    gl_Position = vCoord;
    fTex = vTex;
}
)glsl";

const char kFragmentStart[] = R"glsl(
#define SAMPLE texture
out vec4 outColor;
uniform sampler2D tex01;
uniform vec2 texSize;
uniform vec2 dstSize;
uniform vec2 coefs;
in vec2 fTex;
)glsl";

// The color controls that are not neutral have their #define: LEV_HUE_L
// or LEV_HUE_R, LEV_SAT, and for the levels LEV_IN, LEV_GAMMA and LEV_OUT,
// with _RGB for one value a channel and _A for the one of all channels.
//
// The hue turns the channels round. Between one order of the channels and
// the next lies a Catmull-Rom spline; satHue.y is the way along it.
const char kColorControls[] = R"glsl(
uniform vec2 satHue;
uniform vec4 in_left;
uniform vec4 in_right;
uniform vec4 gamma;
uniform vec4 out_left;
uniform vec4 out_right;
vec3 TurnHue(vec3 before, vec3 here, vec3 after, float way)
{
    return here + 0.5 * way * (after - before
        + way * (before - 5.0 * here + 4.0 * after
        + 3.0 * way * (here - after)));
}
vec3 AdjustColor(vec3 color)
{
#ifdef LEV_HUE_L
    color = TurnHue(color.gbr, color.brg, color, satHue.y);
#endif
#ifdef LEV_HUE_R
    color = TurnHue(color.brg, color, color.gbr, satHue.y);
#endif
#ifdef LEV_SAT
    vec3 grey = vec3((color.r + color.g + color.b) / 3.0);
    color = grey + satHue.x * (color - grey);
#endif
#ifdef LEV_IN_RGB
    color = clamp((color - in_left.rgb) / (in_right.rgb - in_left.rgb), 0.0, 1.0);
#endif
#ifdef LEV_GAMMA_RGB
    color = pow(color, gamma.rgb);
#endif
#ifdef LEV_OUT_RGB
    color = clamp(out_left.rgb + color * (out_right.rgb - out_left.rgb), 0.0, 1.0);
#endif
#ifdef LEV_IN_A
    color = clamp((color - in_left.a) / (in_right.a - in_left.a), 0.0, 1.0);
#endif
#ifdef LEV_GAMMA_A
    color = pow(color, vec3(gamma.a));
#endif
#ifdef LEV_OUT_A
    color = clamp(out_left.a + color * (out_right.a - out_left.a), 0.0, 1.0);
#endif
    return color;
}
)glsl";

const char kLastPassMain[] = R"glsl(
void main()
{
    outColor = vec4(AdjustColor(Filtered()), 1.0);
}
)glsl";

// The nearest pixel or the four around the place, as the texture is set.
const char kPlain[] = R"glsl(
vec3 Filtered()
{
    return SAMPLE(tex01, fTex).rgb;
}
)glsl";

// Many colors lie, on paper, exactly between two the display can show, and
// the last bit of the sum decides which one it gets. So the programs from
// here on add and multiply in the order of the HD mod's.

// Each pixel against those the window has to its right and below it:
// 1 + 2 s of itself less s of each.
const char kSharper[] = R"glsl(
vec3 Filtered()
{
    vec3 color = SAMPLE(tex01, fTex).rgb;
    vec3 right = SAMPLE(tex01, fTex + dFdx(fTex)).rgb;
    vec3 below = SAMPLE(tex01, fTex - dFdy(fTex)).rgb;
    return clamp(color + (2.0 * color - right - below) * coefs.x, 0.0, 1.0);
}
)glsl";

// Each pixel against the four beside it: 1 + 4 s of itself less s of each.
const char kSharpen[] = R"glsl(
vec3 Filtered()
{
    vec2 pixel = 1.0 / texSize;
    float beside = -coefs.x;
    vec3 color = SAMPLE(tex01, fTex + vec2(0.0, pixel.y)).rgb * beside;
    color = color + SAMPLE(tex01, fTex - vec2(pixel.x, 0.0)).rgb * beside;
    color = color + SAMPLE(tex01, fTex).rgb * (coefs.x * 4.0 + 1.0);
    color = color + SAMPLE(tex01, fTex + vec2(pixel.x, 0.0)).rgb * beside;
    color = color + SAMPLE(tex01, fTex - vec2(0.0, pixel.y)).rgb * beside;
    return clamp(color, 0.0, 1.0);
}
)glsl";

// The four pixels around the place, but the way between two of them is
// bent by 6 t^5 - 15 t^4 + 10 t^3, so that most of it stays near a pixel.
const char kHermite[] = R"glsl(
vec3 Filtered()
{
    vec2 place = fTex * texSize - 0.5;
    vec2 first = floor(place);
    vec2 way = place - first;
    way = way * way * way * (way * (way * 6.0 - 15.0) + 10.0);
    return SAMPLE(tex01, (first + 0.5 + way) / texSize).rgb;
}
)glsl";

// 4 x 4 pixels with the weights of a Catmull-Rom spline.
const char kCubic[] = R"glsl(
vec4 Weights(float way)
{
    float square = way * way;
    vec4 powers = vec4(1.0, way, square, square * way);
    return vec4(dot(powers, vec4(0.0, -0.5, 1.0, -0.5)),
                dot(powers, vec4(1.0, 0.0, -2.5, 1.5)),
                dot(powers, vec4(0.0, 0.5, 2.0, -1.5)),
                dot(powers, vec4(0.0, 0.0, -0.5, 0.5)));
}
vec3 Pixel(vec2 pixel)
{
    return SAMPLE(tex01, (pixel + 0.5) / texSize).rgb;
}
vec3 Row(vec2 first, vec4 weights)
{
    return Pixel(first) * weights.x + Pixel(first + vec2(1.0, 0.0)) * weights.y
        + Pixel(first + vec2(2.0, 0.0)) * weights.z
        + Pixel(first + vec2(3.0, 0.0)) * weights.w;
}
vec3 Filtered()
{
    vec2 place = fTex * texSize - 0.5;
    vec2 first = floor(place);
    vec4 across = Weights(place.x - first.x);
    vec4 down = Weights(place.y - first.y);
    first -= 1.0;
    return Row(first, across) * down.x + Row(first + vec2(0.0, 1.0), across) * down.y
        + Row(first + vec2(0.0, 2.0), across) * down.z
        + Row(first + vec2(0.0, 3.0), across) * down.w;
}
)glsl";

// 6 x 6 pixels weighed by sin(pi d) sin(pi d / 3) / (pi d)^2 of their
// distance d; the weights of a row and of a column are divided by their
// sums. The six pixels across or down fall into two threes, each with two
// pixels from one to the next, which are weighed and added together:
//
//     pixel   -2   -1    0  | 1    2    3      | the place, way after 0
//     three    a    b    a  | b    a    b
//
// Weights is given half the distance of the middle one plus a half.
const char kLanczos[] = R"glsl(
vec3 Weights(float middle)
{
    vec3 angle = 6.283185307179586 * vec3(middle - 1.5, middle - 0.5, middle + 0.5);
    angle = max(abs(angle), 0.00001);
    return sin(angle) * sin(angle / 3.0) / (angle * angle);
}
vec3 Three(vec3 columns, float row, vec3 weights)
{
    return SAMPLE(tex01, vec2(columns.x, row)).rgb * weights.x
        + SAMPLE(tex01, vec2(columns.y, row)).rgb * weights.y
        + SAMPLE(tex01, vec2(columns.z, row)).rgb * weights.z;
}
vec2 pixel;
vec3 columnsA, columnsB, acrossA, acrossB;
vec3 Row(float row)
{
    return Three(columnsA, row, acrossA) + Three(columnsB, row, acrossB);
}
vec3 Filtered()
{
    pixel = 1.0 / texSize;
    vec2 place = fTex + 0.5 * pixel;
    vec2 way = fract(place / pixel);
    acrossA = Weights(0.5 - 0.5 * way.x);
    acrossB = Weights(1.0 - 0.5 * way.x);
    vec3 downA = Weights(0.5 - 0.5 * way.y);
    vec3 downB = Weights(1.0 - 0.5 * way.y);
    vec3 one = vec3(1.0);
    float acrossSum = dot(acrossA, one) + dot(acrossB, one);
    float downSum = dot(downA, one) + dot(downB, one);
    acrossA /= acrossSum;
    acrossB /= acrossSum;
    downA /= downSum;
    downB /= downSum;
    // The middle of pixel 0.
    vec2 zero = (-0.5 - way) * pixel + place;
    columnsA = zero.x + pixel.x * vec3(-2.0, 0.0, 2.0);
    columnsB = zero.x + pixel.x * vec3(-1.0, 1.0, 3.0);
    vec3 rowsA = zero.y + pixel.y * vec3(-2.0, 0.0, 2.0);
    vec3 rowsB = zero.y + pixel.y * vec3(-1.0, 1.0, 3.0);
    return Row(rowsA.x) * downA.x + Row(rowsA.y) * downA.y + Row(rowsA.z) * downA.z
        + Row(rowsB.x) * downB.x + Row(rowsB.y) * downB.y + Row(rowsB.z) * downB.z;
}
)glsl";

#if HOMM3_HAS_2XSAI_GLSL
// Two colors count as one when their channels differ little, the
// differences squared and weighed by how bright the eye sees them.
const char k2xSaIStart[] = R"glsl(
bool SameColor(vec3 a, vec3 b)
{
    vec3 apart = a - b;
    return dot(apart * apart, vec3(0.299, 0.587, 0.114)) < 0.006151265;
}
vec3 INTERPOLATE(vec3 a, vec3 b)
{
    return mix(a, b, 0.5);
}
vec3 Q_INTERPOLATE(vec3 a, vec3 b, vec3 c, vec3 d)
{
    return 0.25 * (a + b + c + d);
}
)glsl";

// The pixel A under the place becomes a block of four:
//
//     I E F J
//     G A B K         +-------+----------+
//     H C D L  ---->  | A     | product  |
//     M N O P         +-------+----------+
//                     | prod.1| product2 |
//                     +-------+----------+
const char k2xSaIMain[] = R"glsl(
vec2 pixelA;
vec3 Pixel(float x, float y)
{
    return SAMPLE(tex01, (pixelA + vec2(x, y) + 0.5) / texSize).rgb;
}
void main()
{
    vec2 place = fTex * texSize;
    pixelA = floor(place);
    vec2 part = place - pixelA;
    vec3 colorA = Pixel(0.0, 0.0);
    vec3 product;
    vec3 product1;
    vec3 product2;
    DecideBlock(colorA, Pixel(1.0, 0.0), Pixel(0.0, 1.0), Pixel(1.0, 1.0),
                Pixel(0.0, -1.0), Pixel(1.0, -1.0), Pixel(-1.0, 0.0), Pixel(-1.0, 1.0),
                Pixel(-1.0, -1.0), Pixel(2.0, -1.0), Pixel(2.0, 0.0), Pixel(2.0, 1.0),
                Pixel(-1.0, 2.0), Pixel(0.0, 2.0), Pixel(1.0, 2.0), Pixel(2.0, 2.0),
                product, product1, product2);
    vec3 above = part.x < 0.5 ? colorA : product;
    vec3 below = part.x < 0.5 ? product1 : product2;
    outColor = vec4(part.y < 0.5 ? above : below, 1.0);
}
)glsl";
#endif

#if HOMM3_HAS_FSR1
// AMD's headers use functions of GLSL 4.20, which older versions have as
// extensions. They must be asked for before anything else.
const char kFsrExtensions[] = R"glsl(
#if __VERSION__ < 420
#extension GL_ARB_shader_bit_encoding : enable
#extension GL_ARB_gpu_shader5 : enable
#extension GL_ARB_shading_language_packing : enable
#endif
#define A_GPU 1
#define A_GLSL 1
)glsl";

// The headers divide and take roots roughly, to be fast. The HD mod's
// FSR is exact there. Where it also calculates in another order,
// cmake/fsr1-hd.sed has changed the header.
const char kFsrExact[] = R"glsl(
#ifndef A_STATIC
#define A_STATIC
#endif
#define APrxLoRcpF1(a) (1.0 / (a))
#define APrxLoRsqF1(a) inversesqrt(a)
#define APrxMedRcpF1(a) (1.0 / (a))
)glsl";

// The header asks for one channel of the four pixels round a corner:
//
//     w z
//     x y
const char kEasuStart[] = R"glsl(
#define FSR_EASU_F 1
vec4 FourPixels(vec2 corner, vec3 channel)
{
    vec2 aside = 0.5 / texSize;
    return vec4(dot(SAMPLE(tex01, corner + vec2(-aside.x, aside.y)).rgb, channel),
                dot(SAMPLE(tex01, corner + aside).rgb, channel),
                dot(SAMPLE(tex01, corner + vec2(aside.x, -aside.y)).rgb, channel),
                dot(SAMPLE(tex01, corner - aside).rgb, channel));
}
vec4 FsrEasuRF(vec2 corner) { return FourPixels(corner, vec3(1.0, 0.0, 0.0)); }
vec4 FsrEasuGF(vec2 corner) { return FourPixels(corner, vec3(0.0, 1.0, 0.0)); }
vec4 FsrEasuBF(vec2 corner) { return FourPixels(corner, vec3(0.0, 0.0, 1.0)); }
)glsl";

// The HD mod gives EASU the middle of each pixel where it expects the
// pixel's whole number, so its picture lies half a pixel further up and
// left.
const char kEasuMain[] = R"glsl(
void main()
{
    uvec4 con0;
    uvec4 con1;
    uvec4 con2;
    uvec4 con3;
    FsrEasuCon(con0, con1, con2, con3, texSize.x, texSize.y, texSize.x, texSize.y,
               dstSize.x, dstSize.y);
    vec3 color;
    FsrEasuF(color, fTex * dstSize, con0, con1, con2, con3);
    outColor = vec4(color, 1.0);
}
)glsl";

// RCAS sharpens a pixel against the four beside it. The header asks for
// them by their places, counted in steps of texSize.
const char kRcasStart[] = R"glsl(
#define FSR_RCAS_F 1
vec4 FsrRcasLoadF(vec2 pixel)
{
    return SAMPLE(tex01, pixel / texSize);
}
void FsrRcasInputF(inout float r, inout float g, inout float b) {}
)glsl";

const char kRcasAt[] = R"glsl(
vec3 RcasAt(vec2 place)
{
    uvec4 con;
    FsrRcasCon(con, coefs.x);
    vec3 color;
    FsrRcasF(color.r, color.g, color.b, place * texSize, con);
    return color;
}
)glsl";

const char kRcas[] = R"glsl(
vec3 Filtered()
{
    return RcasAt(fTex);
}
)glsl";

// RCAS, and its picture sharpened once more against the pixels beside.
const char kRcasSharpen[] = R"glsl(
vec3 Filtered()
{
    vec2 pixel = 1.0 / texSize;
    float beside = -coefs.y;
    return RcasAt(fTex + vec2(0.0, pixel.y)) * beside
        + RcasAt(fTex - vec2(pixel.x, 0.0)) * beside
        + RcasAt(fTex) * (coefs.y * 4.0 + 1.0)
        + RcasAt(fTex + vec2(pixel.x, 0.0)) * beside
        + RcasAt(fTex - vec2(0.0, pixel.y)) * beside;
}
)glsl";
#endif

// A little-endian number of the file, or 0 past its end.
std::uint32_t number(const std::vector<u8>& file, std::size_t at, i32 bytes)
{
    std::uint32_t value = 0;
    for (i32 i = 0; i < bytes; ++i) {
        if (at + i < file.size())
            value |= static_cast<std::uint32_t>(file[at + i]) << (8 * i);
    }
    return value;
}

// The entry of a resource directory with this number; 0 for none. Each
// level of the tree is one directory: the kind, the number, the language.
//
//     directory: 12 bytes, how many named and how many numbered entries,
//                the named ones, the numbered ones
//     entry:     number, offset (the top bit: another directory)
std::uint32_t resourceEntry(const std::vector<u8>& file, std::size_t directory, i32 id)
{
    const std::uint32_t named = number(file, directory + 12, 2);
    const std::uint32_t numbered = number(file, directory + 14, 2);
    for (std::uint32_t i = 0; i < numbered; ++i) {
        const std::size_t entry = directory + 16 + (named + i) * 8;
        if (id < 0 || number(file, entry, 4) == static_cast<std::uint32_t>(id))
            return number(file, entry + 4, 4) & 0x7fffffff;
    }
    return 0;
}

// The raw data (RT_RCDATA) of a number in the resources of a Windows
// library. The library is only read, never run.
std::string resourceText(const std::vector<u8>& file, i32 id)
{
    const i32 kRawData = 10;
    const std::size_t header = number(file, 0x3c, 4);
    if (number(file, 0, 2) != 0x5a4d || number(file, header, 4) != 0x4550)
        return std::string();
    const std::uint32_t sections = number(file, header + 6, 2);
    const std::size_t optional = header + 24;
    const std::size_t table = optional + number(file, header + 20, 2);
    // The third data directory of a 32-bit program.
    const std::uint32_t address = number(file, optional + 96 + 2 * 8, 4);
    // Where an address of the loaded library lies in the file.
    auto place = [&](std::uint32_t wanted) -> std::size_t {
        for (std::uint32_t i = 0; i < sections; ++i) {
            const std::size_t section = table + i * 40;
            const std::uint32_t start = number(file, section + 12, 4);
            const std::uint32_t size = number(file, section + 16, 4);
            if (wanted >= start && wanted - start < size)
                return number(file, section + 20, 4) + (wanted - start);
        }
        return file.size();
    };
    const std::size_t root = place(address);
    const std::uint32_t kind = resourceEntry(file, root, kRawData);
    const std::uint32_t entry = kind ? resourceEntry(file, root + kind, id) : 0;
    const std::uint32_t data = entry ? resourceEntry(file, root + entry, -1) : 0;
    if (!data)
        return std::string();
    const std::size_t start = place(number(file, root + data, 4));
    const std::size_t size = number(file, root + data + 4, 4);
    if (start >= file.size() || size > file.size() - start)
        return std::string();
    return std::string(file.begin() + start, file.begin() + start + size);
}

}

ProgramTexts::ProgramTexts(const std::string& library)
{
    if (library.empty())
        return;
    std::FILE* input = openFile(library.c_str(), "rb");
    if (!input) {
        host::log("scaling: there is no %s", library.c_str());
        return;
    }
    std::vector<u8> file;
    u8 buffer[65536];
    std::size_t got;
    while ((got = std::fread(buffer, 1, sizeof(buffer), input)) > 0)
        file.insert(file.end(), buffer, buffer + got);
    std::fclose(input);
    m_easuHeroic = resourceText(file, 56);
    m_easuCustom = resourceText(file, 57);
    m_rcasCustom = resourceText(file, 58);
    if (m_easuHeroic.empty() || m_easuCustom.empty() || m_rcasCustom.empty())
        host::log("scaling: %s does not have all of its programs", library.c_str());
}

std::string ProgramTexts::vertex()
{
    return kVertexText;
}

std::string ProgramTexts::fragment(Program program) const
{
    const std::string start = kFragmentStart;
    const std::string last = start + kColorControls;
    switch (program) {
    case Program::Plain:
        return last + kPlain + kLastPassMain;
    case Program::Sharper:
        return last + kSharper + kLastPassMain;
    case Program::Sharpen:
        return last + kSharpen + kLastPassMain;
    case Program::Hermite:
        return last + kHermite + kLastPassMain;
    case Program::Cubic:
        return last + kCubic + kLastPassMain;
    case Program::Lanczos:
        return last + kLanczos + kLastPassMain;
#if HOMM3_HAS_2XSAI_GLSL
    case Program::Sai:
        return start + k2xSaIStart + joined(g_2xSaIGlsl) + k2xSaIMain;
#endif
#if HOMM3_HAS_FSR1
    case Program::Easu:
        return kFsrExtensions + start + joined(g_ffxA) + kFsrExact + kEasuStart
            + joined(g_ffxFsr1) + kEasuMain;
    case Program::Rcas:
    case Program::RcasSharpen:
        return kFsrExtensions + last + joined(g_ffxA) + kFsrExact + kRcasStart
            + joined(g_ffxFsr1) + kRcasAt + (program == Program::Rcas ? kRcas : kRcasSharpen)
            + kLastPassMain;
#endif
    case Program::EasuHeroic:
        return m_easuHeroic;
    case Program::EasuCustom:
        return m_easuCustom;
    case Program::RcasCustom:
        return m_rcasCustom;
    default:
        return std::string();
    }
}

}
