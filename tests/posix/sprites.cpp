// Draws every frame of every DEF of an installed game with the game's
// drawing functions and with a renderer of its own, and fails where a
// pixel differs.
//
//     homm3_sprites /path/to/Heroes3 [name.def ...]
//
// The renderer below shares nothing with the game's: it unpacks the DEF
// files from their description in docs/formats/sprites.md and draws a
// frame cell by cell, each from its own place in the whole frame:
//
//     requested part (sx,sy,sw,sh)       destination
//        of the frame as shown      +----------------------+
//        (mirrored first)           |guard                 |
//       +--------------+            |   +--------------+   |
//       |  +-----+     |    ----->  |   |canvas +-----+|   |
//       |  |     |     |            |   |       |     ||   |
//       |  +-----+     |            |   |       +-----+|   |
//       +--------------+            |   +--------------+   |
//                                   +----------------------+
//
// The canvas lies in a larger guard, which must stay as it was. Parts and
// canvases are chosen so that every edge cuts runs, at every column for
// the first frame of each group and at changing places for the others.
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <algorithm>
#include <cinttypes>
#include <cstdint>
#include <map>
#include <memory>
#include <set>
#include <string>
#include <vector>

#include "../../src/Platform/Host.h"
#include "Platform/File.h"
#include "Platform/Folder.h"
#include "bitmap16.h"
#include "csprite.h"
#include "lodfile.h"
#include "palette.h"
#include "resourcemanager.h"

namespace {

typedef std::uint16_t Pixel;

i32 g_failed = 0;
i64 g_draws = 0;
std::map<std::string, i64> g_drawsOf;
std::map<std::string, i32> g_failuresOf;

// --- The files ------------------------------------------------------------

// One place of an unpacked frame: a literal colour index plus kLiteral, a
// run's control code, or nothing outside the stored rectangle.
const i32 kNothing = -1;
const i32 kLiteral = 256;

struct Frame {
    std::string name;
    i32 method = 0;
    i32 width = 0, height = 0;
    i32 left = 0, top = 0, storedWidth = 0, storedHeight = 0;
    std::vector<i16> cells;

    i32 cell(i32 x, i32 y) const
    {
        x -= left;
        y -= top;
        if (x < 0 || y < 0 || x >= storedWidth || y >= storedHeight)
            return kNothing;
        return cells[static_cast<std::size_t>(y) * storedWidth + x];
    }
};

struct Definition {
    u32 type = 0;
    std::map<i32, std::vector<Frame>> groups;
};

class Bytes {
public:
    explicit Bytes(const std::vector<u8>& bytes) : m_bytes(bytes) {}
    u32 byte(std::size_t at)
    {
        if (at >= m_bytes.size()) {
            m_bad = true;
            return 0;
        }
        return m_bytes[at];
    }
    u32 half(std::size_t at) { return byte(at) | byte(at + 1) << 8; }
    u32 word(std::size_t at) { return half(at) | half(at + 2) << 16; }
    std::string text(std::size_t at, std::size_t length)
    {
        std::string result;
        for (std::size_t i = 0; i < length && byte(at + i); ++i)
            result += static_cast<char>(byte(at + i));
        return result;
    }
    bool bad() const { return m_bad; }

private:
    const std::vector<u8>& m_bytes;
    bool m_bad = false;
};

// Appends cells of one packet stream until it holds count of them.
void unpack(Bytes& bytes, std::size_t at, bool general, i32 count, std::vector<i16>& cells)
{
    while (count > 0 && !bytes.bad()) {
        u32 code, length;
        if (general) {
            code = bytes.byte(at);
            length = bytes.byte(at + 1) + 1;
            at += 2;
        } else {
            code = bytes.byte(at) >> 5;
            length = (bytes.byte(at) & 31) + 1;
            ++at;
        }
        const bool literal = code == (general ? 255u : 7u);
        for (; length > 0; --length) {
            const i32 value = literal ? kLiteral + static_cast<i32>(bytes.byte(at++))
                                      : static_cast<i32>(code);
            if (count > 0) {
                cells.push_back(static_cast<i16>(value));
                --count;
            }
        }
    }
}

bool readDefinition(const std::vector<u8>& file, Definition& result)
{
    Bytes bytes(file);
    result.type = bytes.word(0);
    const u32 groups = bytes.word(12);
    std::size_t at = 16 + 768;
    for (u32 g = 0; g < groups && !bytes.bad(); ++g) {
        const i32 id = static_cast<i32>(bytes.word(at));
        const u32 count = bytes.word(at + 4);
        std::vector<Frame>& frames = result.groups[id];
        frames.clear();
        for (u32 f = 0; f < count && !bytes.bad(); ++f) {
            Frame frame;
            frame.name = bytes.text(at + 16 + 13 * f, 13);
            const std::size_t header = bytes.word(at + 16 + 13 * count + 4 * f);
            frame.method = static_cast<i32>(bytes.word(header + 4));
            frame.width = static_cast<i32>(bytes.word(header + 8));
            frame.height = static_cast<i32>(bytes.word(header + 12));
            frame.storedWidth = static_cast<i32>(bytes.word(header + 16));
            frame.storedHeight = static_cast<i32>(bytes.word(header + 20));
            frame.left = static_cast<i32>(bytes.word(header + 24));
            frame.top = static_cast<i32>(bytes.word(header + 28));
            const std::size_t data = header + 32;
            if (frame.method < 0 || frame.method > 3 || frame.storedWidth < 0
                || frame.storedHeight < 0 || frame.storedWidth > 4096
                || frame.storedHeight > 4096)
                return false;
            for (i32 y = 0; y < frame.storedHeight && !bytes.bad(); ++y) {
                const std::size_t row = static_cast<std::size_t>(y);
                switch (frame.method) {
                case 0:
                    for (i32 x = 0; x < frame.storedWidth; ++x)
                        frame.cells.push_back(static_cast<i16>(
                            kLiteral + bytes.byte(data + row * frame.storedWidth + x)));
                    break;
                case 1:
                    unpack(bytes, data + bytes.word(data + 4 * row), true, frame.storedWidth,
                           frame.cells);
                    break;
                case 2:
                    unpack(bytes, data + bytes.half(data + 2 * row), false, frame.storedWidth,
                           frame.cells);
                    break;
                case 3:
                    for (i32 x = 0; x < frame.storedWidth; x += 32)
                        unpack(bytes,
                               data + bytes.half(data + 2 * (row * (frame.storedWidth / 32) + x / 32)),
                               false, std::min(32, frame.storedWidth - x), frame.cells);
                    break;
                }
            }
            frames.push_back(std::move(frame));
        }
        at += 16 + 17 * static_cast<std::size_t>(count);
    }
    return !bytes.bad();
}

// --- The renderer ---------------------------------------------------------

struct Colour {
    i32 red, green, blue;
};

Colour split(Pixel pixel) { return { pixel >> 11, pixel >> 5 & 63, pixel & 31 }; }

Pixel join(Colour colour)
{
    return static_cast<Pixel>(colour.red << 11 | colour.green << 5 | colour.blue);
}

Pixel halved(Pixel below)
{
    const Colour c = split(below);
    return join({ c.red / 2, c.green / 2, c.blue / 2 });
}

Pixel threeQuarters(Pixel below)
{
    const Colour c = split(below);
    return join({ c.red / 2 + c.red / 4, c.green / 2 + c.green / 4, c.blue / 2 + c.blue / 4 });
}

Pixel mixed(Pixel above, Pixel below)
{
    const Colour a = split(above), b = split(below);
    return join({ a.red / 2 + b.red / 2, a.green / 2 + b.green / 2, a.blue / 2 + b.blue / 2 });
}

enum class Paint {
    Literals,          // tiles, cursors, interface: the literal colours alone
    LiteralsAndRuns,   // an opaque picture: a run's code is a colour too
    Creature,          // shadows and, with a colour, the outline
    CreatureMixed,     // the same, half transparent
    Flagged,           // literals and the flag's run
    FlaggedMixed,
    LiteralsMixed,     // spell effects
    ObjectShadow,      // the shadows alone
    TileShadow,
};

Pixel paint(Paint kind, i32 cell, Pixel below, const Pixel* palette, Pixel colour)
{
    if (cell == kNothing)
        return below;
    if (cell >= kLiteral) {
        const Pixel above = palette[cell - kLiteral];
        switch (kind) {
        case Paint::ObjectShadow:
        case Paint::TileShadow:
            return below;
        case Paint::CreatureMixed:
        case Paint::FlaggedMixed:
        case Paint::LiteralsMixed:
            return mixed(above, below);
        default:
            return above;
        }
    }
    switch (kind) {
    case Paint::Literals:
    case Paint::LiteralsMixed:
        return below;
    case Paint::LiteralsAndRuns:
        return palette[cell];
    case Paint::Creature:
    case Paint::CreatureMixed:
        if (cell == 1 || (!colour && cell == 7))
            return threeQuarters(below);
        if (cell == 4 || (!colour && cell == 6))
            return halved(below);
        return colour && cell >= 5 && cell <= 7 ? colour : below;
    case Paint::Flagged:
        return cell == 5 && colour ? colour : below;
    case Paint::FlaggedMixed:
        return cell == 5 && colour ? mixed(colour, below) : below;
    case Paint::ObjectShadow:
        return cell == 1 ? threeQuarters(below) : cell == 4 ? halved(below) : below;
    case Paint::TileShadow:
        return cell == 1 || cell == 2 ? threeQuarters(below)
               : cell == 3 || cell == 4 ? halved(below) : below;
    }
    return below;
}

// --- The comparison -------------------------------------------------------

struct Part {
    i32 sx, sy, sw, sh;        // of the frame as shown, scaled
    i32 dx, dy;                // on the canvas
    i32 canvasWidth, canvasHeight;
};

struct Call {
    const char* name;
    Paint kind;
    i32 scale;                 // every scale-th column and row
    bool mirror, upside;
    Pixel colour;
    // Draws the part with the game's function.
    void (*draw)(const CSprite& sprite, i32 group, i32 frame, const Call& call, const Part& part,
                 Pixel* canvas, i32 pitch);
};

const i32 kGuard = 24;

class Comparison {
public:
    void run(const std::string& file, const CSprite& sprite, i32 group, i32 number,
             const Frame& frame, const Call& call, const Part& part)
    {
        const i32 width = part.canvasWidth + 2 * kGuard;
        const i32 height = part.canvasHeight + 2 * kGuard;
        const std::size_t size = static_cast<std::size_t>(width) * height;
        if (m_noise.size() < size) {
            std::uint32_t seed = 12345;
            m_noise.resize(size * 2);
            for (Pixel& pixel : m_noise) {
                seed = seed * 1664525 + 1013904223;
                pixel = static_cast<Pixel>(seed >> 13);
            }
        }
        m_drawn.assign(m_noise.begin(), m_noise.begin() + static_cast<i32>(size));
        m_wanted = m_drawn;
        Pixel* corner = &m_drawn[static_cast<std::size_t>(kGuard) * width + kGuard];
        call.draw(sprite, group, number, call, part, corner, width * 2);

        const Pixel* palette = sprite.GetPalette();
        const i32 shownWidth = (frame.width + call.scale - 1) / call.scale;
        const i32 shownHeight = (frame.height + call.scale - 1) / call.scale;
        for (i32 y = std::max(0, part.dy); y < std::min(part.canvasHeight, part.dy + part.sh);
             ++y) {
            i32 row = part.sy + y - part.dy;
            if (call.upside)
                row = shownHeight - 1 - row;
            for (i32 x = std::max(0, part.dx);
                 x < std::min(part.canvasWidth, part.dx + part.sw); ++x) {
                i32 column = part.sx + x - part.dx;
                if (call.mirror)
                    column = shownWidth - 1 - column;
                Pixel& pixel = m_wanted[static_cast<std::size_t>(kGuard + y) * width + kGuard + x];
                pixel = paint(call.kind, frame.cell(column * call.scale, row * call.scale), pixel,
                              palette, call.colour);
            }
        }
        ++g_draws;
        ++g_drawsOf[call.name];
        if (memcmp(m_drawn.data(), m_wanted.data(), size * sizeof(Pixel)) == 0)
            return;
        i32 wrong = 0, atX = 0, atY = 0;
        for (std::size_t i = 0; i < size; ++i) {
            if (m_drawn[i] == m_wanted[i])
                continue;
            if (!wrong++) {
                atX = static_cast<i32>(i % width) - kGuard;
                atY = static_cast<i32>(i / width) - kGuard;
            }
        }
        ++g_failed;
        if (++g_failuresOf[call.name] <= 5 || getenv("HOMM3_ALL"))
            printf("FAIL %s group %d frame %d (%s, method %d, %dx%d): %s%s%s, part %d,%d %dx%d at "
                   "%d,%d of %dx%d: %d pixels, first at %d,%d\n",
                   file.c_str(), group, number, frame.name.c_str(), frame.method, frame.width,
                   frame.height, call.name, call.mirror ? " mirrored" : "",
                   call.upside ? " upside down" : "", part.sx, part.sy, part.sw, part.sh, part.dx,
                   part.dy, part.canvasWidth, part.canvasHeight, wrong, atX, atY);
    }

private:
    std::vector<Pixel> m_noise, m_drawn, m_wanted;
};

const Pixel kColour = 0xffe0;

#define HOMM3_PART part.sx, part.sy, part.sw, part.sh, canvas, part.dx, part.dy, \
                   part.canvasWidth, part.canvasHeight, pitch
#define HOMM3_CALL [](const CSprite& sprite, i32 group, i32 frame, const Call& call, \
                      const Part& part, Pixel* canvas, i32 pitch)
#define HOMM3_UNUSED (void)group, (void)frame, (void)call

// What the game may draw a frame of a method with, and what must come
// out. The functions of the adventure map take group 0 alone.
std::vector<Call> callsFor(i32 method, i32 group)
{
    std::vector<Call> calls;
    for (i32 mirror = 0; mirror < 2; ++mirror) {
        const bool flip = mirror != 0;
        calls.push_back({ "Draw", Paint::Literals, 1, flip, false, 0, HOMM3_CALL {
            HOMM3_UNUSED;
            sprite.Draw(group, frame, HOMM3_PART, call.mirror, true);
        } });
        for (Pixel colour : { Pixel(0), kColour }) {
            calls.push_back({ "DrawCreature",
                              method == 1 ? Paint::Creature
                                          : method == 3 ? Paint::Flagged : Paint::Literals,
                              1, flip, false, colour, HOMM3_CALL {
                HOMM3_UNUSED;
                sprite.DrawCreature(group, frame, HOMM3_PART, call.mirror, call.colour);
            } });
            if (method == 1)
                calls.push_back({ "DrawCreatureAlpha", Paint::CreatureMixed, 1, flip, false, colour,
                                  HOMM3_CALL {
                    HOMM3_UNUSED;
                    sprite.DrawCreatureAlpha(group, frame, HOMM3_PART, call.mirror, call.colour);
                } });
        }
        if (method == 1) {
            calls.push_back({ "Draw opaque", Paint::LiteralsAndRuns, 1, flip, false, 0, HOMM3_CALL {
                HOMM3_UNUSED;
                sprite.Draw(group, frame, HOMM3_PART, call.mirror, false);
            } });
            calls.push_back({ "DrawSpellEffect", Paint::LiteralsMixed, 1, flip, false, 0,
                              HOMM3_CALL {
                HOMM3_UNUSED;
                sprite.DrawSpellEffect(group, frame, HOMM3_PART, call.mirror, true);
            } });
        }
        if (method == 3) {
            calls.push_back({ "DrawHero", Paint::Literals, 1, flip, false, 0, HOMM3_CALL {
                HOMM3_UNUSED;
                sprite.DrawHero(group, frame, HOMM3_PART, call.mirror);
            } });
            calls.push_back({ "DrawHeroShadow", Paint::ObjectShadow, 1, flip, false, 0, HOMM3_CALL {
                HOMM3_UNUSED;
                sprite.DrawHeroShadow(group, frame, HOMM3_PART, call.mirror);
            } });
            calls.push_back({ "DrawHeroAlpha", Paint::FlaggedMixed, 1, flip, false, 0, HOMM3_CALL {
                HOMM3_UNUSED;
                sprite.DrawHeroAlpha(group, frame, HOMM3_PART, call.mirror);
            } });
        }
        if (group != 0)
            continue;
        calls.push_back({ "DrawAdvObjWithFlag",
                          method == 1 ? Paint::Creature
                                      : method == 3 ? Paint::Flagged : Paint::Literals,
                          1, flip, false, kColour, HOMM3_CALL {
            HOMM3_UNUSED;
            sprite.DrawAdvObjWithFlag(frame, HOMM3_PART, call.colour, call.mirror);
        } });
        if (method == 3)
            calls.push_back({ "DrawAdvObjWithFlagAlpha", Paint::FlaggedMixed, 1, flip, false,
                              kColour, HOMM3_CALL {
                HOMM3_UNUSED;
                sprite.DrawAdvObjWithFlagAlpha(frame, HOMM3_PART, call.colour, call.mirror);
            } });
        // Only tiles are ever turned upside down.
        const bool tile = method == 0 || method == 2;
        for (i32 upside = 0; upside < (tile ? 2 : 1); ++upside) {
            const bool turn = upside != 0;
            calls.push_back({ "DrawTile", Paint::Literals, 1, flip, turn, 0, HOMM3_CALL {
                HOMM3_UNUSED;
                sprite.DrawTile(frame, HOMM3_PART, call.mirror, call.upside);
            } });
            if (!tile)
                continue;
            calls.push_back({ "DrawTileShadow", Paint::TileShadow, 1, flip, turn, 0, HOMM3_CALL {
                HOMM3_UNUSED;
                sprite.DrawTileShadow(frame, HOMM3_PART, call.mirror, call.upside);
            } });
            calls.push_back({ "DrawTileScaled50", Paint::Literals, 2, flip, turn, 0, HOMM3_CALL {
                HOMM3_UNUSED;
                sprite.DrawTileScaled50(frame, HOMM3_PART, call.mirror, call.upside);
            } });
            calls.push_back({ "DrawTileScaled25", Paint::Literals, 4, flip, turn, 0, HOMM3_CALL {
                HOMM3_UNUSED;
                sprite.DrawTileScaled25(frame, HOMM3_PART, call.mirror, call.upside);
            } });
        }
    }
    if (group == 0 && method == 3) {
        calls.push_back({ "DrawAdvObjWithFlagScaled50", Paint::Flagged, 2, false, false, kColour,
                          HOMM3_CALL {
            HOMM3_UNUSED;
            sprite.DrawAdvObjWithFlagScaled50(frame, HOMM3_PART, call.colour);
        } });
        calls.push_back({ "DrawAdvObjWithFlagScaled25", Paint::Flagged, 4, false, false, kColour,
                          HOMM3_CALL {
            HOMM3_UNUSED;
            sprite.DrawAdvObjWithFlagScaled25(frame, HOMM3_PART, call.colour);
        } });
        calls.push_back({ "DrawAdvObjShadowScaled50", Paint::ObjectShadow, 2, false, false, 0,
                          HOMM3_CALL {
            HOMM3_UNUSED;
            sprite.DrawAdvObjShadowScaled50(frame, HOMM3_PART);
        } });
        calls.push_back({ "DrawAdvObjShadowScaled25", Paint::ObjectShadow, 4, false, false, 0,
                          HOMM3_CALL {
            HOMM3_UNUSED;
            sprite.DrawAdvObjShadowScaled25(frame, HOMM3_PART);
        } });
    }
    return calls;
}

i32 within(i32 value, i32 low, i32 high) { return std::max(low, std::min(high, value)); }

void compareFrame(const std::string& file, const CSprite& sprite, i32 group, i32 number,
                  const Frame& frame)
{
    static Comparison comparison;
    static u32 turn = 0;
    for (const Call& call : callsFor(frame.method, group)) {
        const i32 width = (frame.width + call.scale - 1) / call.scale;
        const i32 height = (frame.height + call.scale - 1) / call.scale;
        // The whole frame, with room around it.
        comparison.run(file, sprite, group, number, frame, call,
                       { 0, 0, width, height, 3, 2, width + 6, height + 5 });
        // A canvas that cuts the stored rectangle on all four sides, each
        // time elsewhere.
        ++turn;
        i32 left = frame.left / call.scale, top = frame.top / call.scale;
        const i32 wide = std::max(1, frame.storedWidth / call.scale);
        const i32 tall = std::max(1, frame.storedHeight / call.scale);
        if (call.mirror)
            left = width - left - wide;
        if (call.upside)
            top = height - top - tall;
        const i32 cutLeft = static_cast<i32>(turn * 7 % static_cast<u32>(wide));
        const i32 cutTop = static_cast<i32>(turn * 5 % static_cast<u32>(tall));
        const i32 restWide = wide - cutLeft, restTall = tall - cutTop;
        comparison.run(file, sprite, group, number, frame, call,
                       { 0, 0, width, height, -(left + cutLeft), -(top + cutTop),
                         1 + static_cast<i32>(turn * 11 % static_cast<u32>(restWide)),
                         1 + static_cast<i32>(turn * 3 % static_cast<u32>(restTall)) });
        // The same with a part of the frame, as the map draws its cells.
        const i32 sx = within(left + cutLeft, 0, width - 1);
        const i32 sy = within(top + cutTop, 0, height - 1);
        comparison.run(file, sprite, group, number, frame, call,
                       { sx, sy, std::min(32, width - sx), std::min(32, height - sy),
                         static_cast<i32>(turn % 40) - 20, static_cast<i32>(turn % 36) - 18, 34, 30 });
        if (number != 0 || wide > 400)
            continue;
        // Every column of the first frame, by the canvas and by the part.
        for (i32 column = 0; column < wide; ++column) {
            comparison.run(file, sprite, group, number, frame, call,
                           { 0, 0, width, height, -(left + column), -top, 1 + column % 3, tall });
            if (left + column >= 0 && left + column < width)
                comparison.run(file, sprite, group, number, frame, call,
                               { left + column, 0, std::min(1 + column % 5, width - left - column),
                                 height, 2, 1, 9, height + 2 });
        }
    }
}

std::string resolved(const std::string& path)
{
    const auto gamePath = utf8::View::parse(path.c_str());
    return platform::fileExists(gamePath) ? platform::systemPathOf(gamePath).bytes() : "";
}

// Frames of one name in several files, which the game's cache tells apart
// by their names alone.
struct NamedFrame {
    std::string file;
    std::size_t sum;
};

}

i32 main(i32 argc, char** argv)
{
    if (argc < 2 || !argv[1][0]) {
        printf("skipped: name an installed game (HOMM3_DATA) to draw its sprites\n");
        return 77;
    }
    std::string data = resolved(std::string(argv[1]) + "/Data");
    if (data.empty())
        data = argv[1];
    ResourceManager::SetPath(utf8::Text::fromBytes(data + "/"));
    ResourceManager::SetPixelFormat(0xf800, 0x07e0, 0x001f);
    CSpriteFrame::SetPixelFormat(0xf800, 0x07e0, 0x001f);
    ResourceManager::t_open_errors error = ResourceManager::openErrorGeneric;
    if (!ResourceManager::Open(true, true, &error)) {
        printf("the resource manager does not open %s\n", data.c_str());
        return 1;
    }

    i32 files = 0, frames = 0;
    std::map<i32, i32> methods;
    std::map<std::string, NamedFrame> named;
    i32 collisions = 0;
    std::set<std::pair<std::string, std::string>> sharing;
    std::map<std::string, bool> seen;
    for (const char* archiveName : { "h3sprite.lod", "h3ab_spr.lod" }) {
        std::unique_ptr<LODFile> archive(new LODFile);
        if (archive->open(utf8::Text::fromBytes(resolved(data + "/" + archiveName)), 1) != 0) {
            printf("cannot open %s\n", archiveName);
            return 1;
        }
        for (const LODEntry& entry : archive->subindex) {
            std::string name = entry.name.c_str();
            std::transform(name.begin(), name.end(), name.begin(),
                           [](u8 c) { return static_cast<char>(tolower(c)); });
            if (name.size() < 4 || name.compare(name.size() - 4, 4, ".def") != 0)
                continue;
            if (argc > 2 && std::none_of(argv + 2, argv + argc, [&](const char* wanted) {
                    return strcasecmp(wanted, name.c_str()) == 0; }))
                continue;
            if (seen[name])
                continue;
            seen[name] = true;
            std::vector<u8> bytes(static_cast<std::size_t>(entry.size));
            Definition definition;
            CSprite* sprite = nullptr;
            // The archive the game takes the name from.
            LODFile* source = ResourceManager::PointToSpriteResource(entry.name);
            LODEntry* chosen = source ? source->getItemIndex(entry.name) : nullptr;
            if (chosen)
                bytes.resize(static_cast<std::size_t>(chosen->size));
            if (!chosen || source->read(bytes.data(), chosen->size) != 0) {
                printf("FAIL %s: cannot be read\n", name.c_str());
                ++g_failed;
                continue;
            }
            if (!readDefinition(bytes, definition)) {
                // SGTWMTA.DEF and SGTWMTB.DEF keep compact headers under a
                // type that has none (docs/formats/sprites.md); the game never
                // loads them.
                printf("%s: not a sprite the game can load\n", name.c_str());
                continue;
            }
            sprite = ResourceManager::GetSprite(entry.name);
            if (!sprite) {
                printf("FAIL %s: does not load\n", name.c_str());
                ++g_failed;
                continue;
            }
            ++files;
            for (const auto& group : definition.groups) {
                for (std::size_t i = 0; i < group.second.size(); ++i) {
                    const Frame& frame = group.second[i];
                    if (frame.storedWidth == 0 || frame.storedHeight == 0)
                        continue;
                    ++frames;
                    ++methods[frame.method];
                    std::size_t sum = static_cast<std::size_t>(frame.method);
                    for (i16 cell : frame.cells)
                        sum = sum * 31 + static_cast<u16>(cell);
                    std::string key = frame.name;
                    std::transform(key.begin(), key.end(), key.begin(), [](u8 c) {
                        return static_cast<char>(tolower(c)); });
                    const auto found = named.emplace(key, NamedFrame { name, sum }).first;
                    if (found->second.sum != sum) {
                        ++collisions;
                        sharing.insert({ found->second.file, name });
                    }
                    compareFrame(name, *sprite, group.first, static_cast<i32>(i), frame);
                }
            }
            ResourceManager::Dispose(sprite);
        }
    }
    // Files that give different pictures the same names, loaded together
    // in either order.
    for (const auto& pair : sharing) {
        for (bool swap : { false, true }) {
            CSprite* first = ResourceManager::GetSprite(utf8::View::parse((swap ? pair.second : pair.first).c_str()));
            const std::string& name = swap ? pair.first : pair.second;
            CSprite* second = ResourceManager::GetSprite(utf8::View::parse(name.c_str()));
            LODFile* source = ResourceManager::PointToSpriteResource(utf8::View::parse(name.c_str()));
            LODEntry* entry = source ? source->getItemIndex(utf8::View::parse(name.c_str())) : nullptr;
            std::vector<u8> bytes(entry ? static_cast<std::size_t>(entry->size) : 0);
            Definition definition;
            if (!first || !second || !entry || source->read(bytes.data(), entry->size) != 0
                || !readDefinition(bytes, definition)) {
                printf("FAIL %s: does not load beside its namesakes\n", name.c_str());
                ++g_failed;
                continue;
            }
            for (const auto& group : definition.groups)
                for (std::size_t i = 0; i < group.second.size(); ++i)
                    if (group.second[i].storedWidth && group.second[i].storedHeight)
                        compareFrame(name, *second, group.first, static_cast<i32>(i),
                                     group.second[i]);
            ResourceManager::Dispose(second);
            ResourceManager::Dispose(first);
        }
    }
    for (const auto& call : g_drawsOf)
        printf("%-28s %10" PRId64 " draws, %d wrong\n", call.first.c_str(), call.second,
               g_failuresOf[call.first]);
    printf("%d pairs of files share the names of different pictures\n",
           static_cast<i32>(sharing.size()));
    printf("%d files, %d frames (method 0: %d, 1: %d, 2: %d, 3: %d), %" PRId64 " draws, "
           "%d wrong; %d frame names with several pictures\n",
           files, frames, methods[0], methods[1], methods[2], methods[3], g_draws, g_failed,
           collisions);
    if (!frames) {
        printf("no frame was compared\n");
        return 1;
    }
    return g_failed || platform::host::reported() ? 1 : 0;
}
