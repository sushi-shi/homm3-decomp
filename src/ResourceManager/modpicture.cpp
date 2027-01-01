#pragma warning(disable: 4786) // long names of the standard containers
#include "modpicture.h"
#include "bitmap16.h"
#include "palette.h"
#include <map>
#include <stdio.h>
#include <string>
#include <string.h>
#include <zlib.h>

typedef std::vector<unsigned char> Bytes;

struct TZipEntry {
    int archive;
    ResourceManager::TPictureOwner owner;
    unsigned long at;
    unsigned long packed;
    unsigned long size;
    int method;
};
typedef std::map<std::string, TZipEntry> TZipEntries;
typedef std::map<std::string, ModPicture*> TModPictures;
static std::vector<std::string> g_archives;
static TZipEntries g_entries;
static TZipEntries g_classEntries;
static bool g_classesShown;
static TModPictures g_pictures;
static std::map<std::string, const unsigned short*> g_playerColors;
static const unsigned char* g_blues;    // the colours of the second player, red, green, blue

// The records of a .zip by their signatures. The last of them can stand before a
// comment of 65535 bytes.
enum { fileSignature = 0x04034b50, rowSignature = 0x02014b50, endSignature = 0x06054b50 };
enum { rowBytes = 46, endBytes = 22, longestEnd = 65557 };
enum { stored = 0, deflated = 8 };      // TZipEntry::method

// The kinds of a PNG and the filters of its lines.
enum { gray = 0, trueColor = 2, indexed = 3, grayAlpha = 4, trueColorAlpha = 6 };
enum { signatureBytes = 8 };             // of the file
enum { filterNone, filterLeft, filterAbove, filterAverage, filterPaeth };

enum { playerColors = 32 };     // of one player in the palette of the players

static unsigned low16(const unsigned char* p) { return p[0] | p[1] << 8; }
static unsigned long low32(const unsigned char* p) { return low16(p) | static_cast<unsigned long>(low16(p + 2)) << 16; }
static unsigned long high32(const unsigned char* p)
{
    return static_cast<unsigned long>(p[0]) << 24 | static_cast<unsigned long>(p[1]) << 16 | p[2] << 8 | p[3];
}

// "Data/Defs/Name.def/0_12.png" is called "name.def/0_12" here, and
// "Data/Pcx/any/folder/Name.png" is "name.pcx". Other files have no name.
static std::string pictureName(std::string path)
{
    for (size_t i = 0; i < path.size(); ++i)
        path[i] = path[i] == '\\' ? '/' : static_cast<char>(tolower(path[i]));
    if (path.size() < 14 || path.compare(path.size() - 4, 4, ".png"))
        return "";
    path.erase(path.size() - 4);
    if (!path.compare(0, 10, "data/defs/"))
        return path.substr(10);
    if (!path.compare(0, 9, "data/pcx/"))
        return path.substr(path.rfind('/') + 1) + ".pcx";
    return "";
}

// The University, Help and script pictures use the game's skill names.
// The windows with Master and Grandmaster ranks use OpenClassSheets' aliases.
static std::string classPictureName(const std::string& name)
{
    static const char* const sheets[][2] = {
        { "secskill.def", "acskil44.def" }, { "secsk32.def", "acskil32.def" }, { "secsk82.def", "acskil82.def" }
    };
    const size_t end = name.find('/');
    for (int i = 0; i < sizeof(sheets) / sizeof(sheets[0]); ++i)
        if (!name.compare(0, end, sheets[i][0]))
            return sheets[i][1] + name.substr(end);
    return name;
}

static std::string tenSkillPictureName(const std::string& name)
{
    return name.compare(0, 7, "heroscr") ? name : "tenscr" + name.substr(7);
}

// WoG calls the pictures of the menus zmenung.def, zssarm.def, ztback.def, znewgam.pcx, and
// falls back to those of the game (Data\Redirections\Missing\era.json).
static std::string menuPictureName(const std::string& name)
{
    static const char* const starts[][2] = {
        { "zmenu", "mmenu" }, { "zss", "css" }, { "zt", "gt" }, { "znewgam.", "newgame." }, { "zloadgam.", "loadgame." }
    };
    for (int i = 0; i < sizeof(starts) / sizeof(starts[0]); ++i) {
        const size_t length = strlen(starts[i][0]);
        if (!name.compare(0, length, starts[i][0]))
            return starts[i][1] + name.substr(length);
    }
    return name;
}

// Most sprites have no such picture. A bit for each known name, without the
// frame, answers for them at once.
enum { nameBits = 4096 };
static unsigned char g_names[nameBits / 8];

static unsigned nameBit(const char* name)
{
    unsigned hash = 0;
    for (; *name && *name != '/'; ++name)
        hash = hash * 33 + (*name | 0x20);
    return hash % nameBits;
}

static void knowName(const char* name)
{
    const unsigned bit = nameBit(name);
    g_names[bit / 8] |= 1 << bit % 8;
}

static bool mayBeKnown(const char* name)
{
    const unsigned bit = nameBit(name);
    return (g_names[bit / 8] >> bit % 8 & 1) != 0;
}

//     | file | file | ... | row | row | ... | end record |
//                         ^ directory        ^ in the last 64 KB
bool ResourceManager::OpenModPictures(const char* path, TPictureOwner owner)
{
    FILE* file = fopen(path, "rb");
    if (!file)
        return false;
    fseek(file, 0, SEEK_END);
    const long length = ftell(file);
    const long tail = length < longestEnd ? length : longestEnd;
    Bytes data(tail + 1);
    fseek(file, length - tail, SEEK_SET);
    fread(&data[0], 1, tail, file);
    long end = tail - endBytes;
    while (end >= 0 && low32(&data[end]) != endSignature)
        --end;
    if (end < 0) {
        fclose(file);
        return false;
    }
    const unsigned long bytes = low32(&data[end + 12]);
    const unsigned long start = low32(&data[end + 16]);
    if (static_cast<long>(start + bytes) > length) {
        fclose(file);
        return false;
    }
    data.assign(bytes + 1, 0);
    fseek(file, start, SEEK_SET);
    fread(&data[0], 1, bytes, file);
    fclose(file);
    const int archive = g_archives.size();
    g_archives.push_back(path);
    unsigned long at = 0;
    while (at + rowBytes <= bytes && low32(&data[at]) == rowSignature) {
        const unsigned char* row = &data[at];
        const unsigned letters = low16(row + 28);
        const unsigned long next = at + rowBytes + letters + low16(row + 30) + low16(row + 32);
        if (next > bytes)
            break;
        std::string name = pictureName(std::string(reinterpret_cast<const char*>(row + rowBytes), letters));
        if (owner == PicturesOfTenSkills)
            name = tenSkillPictureName(name);
        else if (owner == PicturesOfMenus)
            name = menuPictureName(name);
        else if (owner == PicturesOfWallpapers && !name.empty())
            name = "rw_" + name;
        if (!name.empty()) {
            TZipEntry entry;
            entry.archive = archive;
            entry.owner = owner;
            entry.method = low16(row + 10);
            entry.packed = low32(row + 20);
            entry.size = low32(row + 24);
            entry.at = low32(row + 42);
            (owner == PicturesOfClasses ? g_classEntries : g_entries).insert(TZipEntries::value_type(name, entry));
            knowName(name.c_str());
            if (owner == PicturesOfClasses) {
                const std::string alias = classPictureName(name);
                if (alias != name) {
                    g_classEntries.insert(TZipEntries::value_type(alias, entry));
                    knowName(alias.c_str());
                }
            }
        }
        at = next;
    }
    return true;
}

void ResourceManager::CloseModPictures()
{
    for (TModPictures::iterator i = g_pictures.begin(); i != g_pictures.end(); ++i)
        delete i->second;
    g_pictures.clear();
    g_playerColors.clear();
    g_entries.clear();
    g_classEntries.clear();
    g_archives.clear();
    memset(g_names, 0, sizeof(g_names));
}

void ResourceManager::ShowClassPictures(bool on)
{
    g_classesShown = on;
}

static bool readEntry(const TZipEntry& entry, Bytes& result)
{
    FILE* file = fopen(g_archives[entry.archive].c_str(), "rb");
    if (!file)
        return false;
    unsigned char head[30];
    fseek(file, entry.at, SEEK_SET);
    bool good = fread(head, 1, sizeof(head), file) == sizeof(head) && low32(head) == fileSignature;
    // zlib 1.1.3 wants one more byte behind a stream without a header.
    Bytes packed(entry.packed + 1);
    if (good) {
        fseek(file, low16(head + 26) + low16(head + 28), SEEK_CUR);
        good = fread(&packed[0], 1, entry.packed, file) == entry.packed;
    }
    fclose(file);
    if (!good)
        return false;
    if (entry.method == stored) {
        result.assign(packed.begin(), packed.end() - 1);
        return true;
    }
    if (entry.method != deflated)
        return false;
    result.assign(entry.size + 1, 0);
    z_stream stream;
    memset(&stream, 0, sizeof(stream));
    if (inflateInit2(&stream, -MAX_WBITS) != Z_OK)
        return false;
    stream.next_in = &packed[0];
    stream.avail_in = packed.size();
    stream.next_out = &result[0];
    stream.avail_out = entry.size;
    good = inflate(&stream, Z_FINISH) >= Z_OK || stream.total_out == entry.size;
    good = good && stream.total_out == entry.size;
    inflateEnd(&stream);
    result.pop_back();
    return good;
}

static int paeth(int a, int b, int c)
{
    const int p = a + b - c;
    const int pa = p > a ? p - a : a - p;
    const int pb = p > b ? p - b : b - p;
    const int pc = p > c ? p - c : c - p;
    return pa <= pb && pa <= pc ? a : pb <= pc ? b : c;
}

// PNG: length, name, data and checksum of each part. A line of the unpacked
// IDAT begins with the number of its filter. No mod uses interlaced ones.
static ModPicture* decode(const Bytes& data, ResourceManager::TPictureOwner owner)
{
    if (data.size() < 45 || memcmp(&data[0], "\x89PNG\r\n\x1a\n", signatureBytes))
        return NULL;
    const int width = high32(&data[16]);
    const int height = high32(&data[20]);
    const int depth = data[24];
    const int kind = data[25];
    static const int channelsOf[trueColorAlpha + 1] = {1, 0, 3, 1, 2, 0, 4};
    if (width <= 0 || height <= 0 || width > 4096 || height > 4096 || kind > trueColorAlpha || !channelsOf[kind] || data[28])
        return NULL;
    const int channels = channelsOf[kind];
    Bytes packed;
    unsigned char colors[256][4];
    memset(colors, 255, sizeof(colors));
    bool keyed = false;
    int key[3] = {0, 0, 0};     // the color of a gray or true-color picture that is not drawn
    unsigned long at = signatureBytes;
    while (at + 12 <= data.size()) {
        const unsigned long size = high32(&data[at]);
        const unsigned char* part = &data[at + 4];
        if (size > data.size() - at - 12)
            return NULL;
        unsigned long i;
        if (!memcmp(part, "PLTE", 4)) {
            for (i = 0; i < size && i < 768; ++i)
                colors[i / 3][i % 3] = part[4 + i];
        } else if (!memcmp(part, "tRNS", 4)) {
            keyed = true;
            for (i = 0; i < size && i < 256; ++i) {
                if (kind == indexed)
                    colors[i][3] = part[4 + i];
                else if (i < 6)
                    key[i / 2] = (key[i / 2] << 8 & 0xff00) | part[4 + i];
            }
        } else if (!memcmp(part, "IDAT", 4)) {
            packed.insert(packed.end(), part + 4, part + 4 + size);
        }
        at += size + 12;
    }
    const int line = (width * channels * depth + 7) / 8;
    const int step = (channels * depth + 7) / 8;
    Bytes raw((line + 1) * height);
    uLongf total = raw.size();
    if (packed.empty() || uncompress(&raw[0], &total, &packed[0], packed.size()) != Z_OK || total != raw.size())
        return NULL;
    ModPicture* result = new ModPicture;
    result->width = width;
    result->height = height;
    if (kind >= grayAlpha || keyed)
        result->blend = owner == ResourceManager::PicturesOfMenus ? ModPicture::MenuAlpha : ModPicture::EraAlpha;
    result->pixels.resize(width * height * 4);
    unsigned char* out = &result->pixels[0];
    for (int y = 0; y < height; ++y) {
        unsigned char* row = &raw[y * (line + 1) + 1];
        const unsigned char* above = y ? row - line - 1 : NULL;
        const int filter = row[-1];
        for (int i = 0; i < line; ++i) {
            const int a = i >= step ? row[i - step] : 0;
            const int b = above ? above[i] : 0;
            const int c = above && i >= step ? above[i - step] : 0;
            if (filter == filterLeft)
                row[i] += a;
            else if (filter == filterAbove)
                row[i] += b;
            else if (filter == filterAverage)
                row[i] += (a + b) / 2;
            else if (filter == filterPaeth)
                row[i] += paeth(a, b, c);
        }
        for (int x = 0; x < width; ++x, out += 4) {
            int v[4];
            for (int n = 0; n < channels; ++n) {
                const int bit = (x * channels + n) * depth;
                v[n] = depth >= 8 ? row[bit / 8] : row[bit / 8] >> (8 - depth - bit % 8) & (1 << depth) - 1;
                if (depth < 8 && kind == gray)
                    v[n] = v[n] * 255 / ((1 << depth) - 1);
            }
            if (kind == indexed) {
                memcpy(out, colors[v[0]], 4);
            } else {
                out[0] = v[0];
                out[1] = v[kind == trueColor || kind == trueColorAlpha ? 1 : 0];
                out[2] = v[kind == trueColor || kind == trueColorAlpha ? 2 : 0];
                out[3] = kind == grayAlpha ? v[1] : kind == trueColorAlpha ? v[3] : 255;
                if (keyed && (kind == gray ? v[0] == key[0] : kind == trueColor && v[0] == key[0] && v[1] == key[1] && v[2] == key[2]))
                    out[3] = 0;
            }
        }
    }
    return result;
}

static ModPicture* load(const TZipEntries& entries, const std::string& name, const std::string& key)
{
    TModPictures::iterator found = g_pictures.find(key);
    if (found != g_pictures.end())
        return found->second;
    ModPicture* picture = NULL;
    TZipEntries::const_iterator entry = entries.find(name);
    Bytes data;
    if (entry != entries.end() && readEntry(entry->second, data))
        picture = decode(data, entry->second.owner);
    g_pictures[key] = picture;
    return picture;
}

static ModPicture* find(const std::string& name)
{
    ModPicture* picture = g_classesShown ? load(g_classEntries, name, "+" + name) : NULL;
    return picture ? picture : load(g_entries, name, name);
}

// SN:R of ERM: a frame of a .def that shows another picture.
typedef std::map<std::string, std::string> TRedirects;
static TRedirects g_redirects;

static std::string lower(const char* text)
{
    std::string result(text);
    for (size_t i = 0; i < result.size(); ++i)
        result[i] = static_cast<char>(tolower(result[i]));
    return result;
}

static int firstBit(unsigned mask)
{
    int shift = 0;
    while (mask && !(mask >> shift & 1))
        ++shift;
    return shift;
}

// The 8 bit value of one channel of a pixel of the screen.
static unsigned channel(unsigned pixel, unsigned mask)
{
    const int shift = firstBit(mask);
    return ((pixel & mask) >> shift) * (256 / ((mask >> shift) + 1));
}

// ERA's TRawImage16::ReplaceColors (0x455ADC) converts both the PNG
// and the blue palette before matching the first entry. On a 565 screen
// blues 15 and 16 coincide, but their replacements for Red differ.
// TRawImage32::ReplaceColors (0x4562F8) keeps all three channels.
static unsigned playerColorKey(const unsigned char* rgb, bool solid)
{
    if (solid)
        return TPalette16::Pixel(rgb[0], rgb[1], rgb[2]);
    return rgb[0] << 16 | rgb[1] << 8 | rgb[2];
}

static void findBlues(ModPicture& picture)
{
    const bool solid = picture.blend == ModPicture::Solid;
    unsigned blues[playerColors];
    for (int i = 0; i < playerColors; ++i)
        blues[i] = playerColorKey(g_blues + i * 3, solid);
    for (size_t at = 0; at < picture.pixels.size(); at += 4) {
        const unsigned char* pixel = &picture.pixels[at];
        if (pixel[3] != 255 || pixel[2] <= pixel[1])
            continue;
        const unsigned color = playerColorKey(pixel, solid);
        for (int i = 0; i < playerColors; ++i)
            if (blues[i] == color) {
                picture.colored.push_back(at / 4 * playerColors + i);
                break;
            }
    }
}

// ERA (0x46EECC, 0x46C994) keeps the player by the name of the picture.
static const ModPicture* inPlayerColors(ModPicture* picture, const std::string& name)
{
    const std::map<std::string, const unsigned short*>::const_iterator found = g_playerColors.find(name);
    if (!picture || found == g_playerColors.end() || picture->colors == found->second)
        return picture;
    if (!picture->colors)
        findBlues(*picture);
    picture->colors = found->second;
    for (size_t i = 0; i < picture->colored.size(); ++i) {
        const unsigned color = picture->colors[picture->colored[i] % playerColors];
        unsigned char* pixel = &picture->pixels[picture->colored[i] / playerColors * 4];
        pixel[0] = static_cast<unsigned char>(channel(color, Bitmap16Bit::red_mask));
        pixel[1] = static_cast<unsigned char>(channel(color, Bitmap16Bit::green_mask));
        pixel[2] = static_cast<unsigned char>(channel(color, Bitmap16Bit::blue_mask));
    }
    return picture;
}

const ModPicture* ResourceManager::GetModPicture(const char* pcx)
{
    if (!mayBeKnown(pcx))
        return NULL;
    const std::string name = lower(pcx);
    return inPlayerColors(find(name), name);
}

bool ResourceManager::HasModPicture(const char* pcx)
{
    const std::string name = lower(pcx);
    return g_entries.find(name) != g_entries.end()
        || (g_classesShown && g_classEntries.find(name) != g_classEntries.end());
}

void ResourceManager::ColorModPicture(const char* name, const unsigned char* blues, const unsigned short* colors)
{
    if (!mayBeKnown(name))
        return;
    g_blues = blues;
    g_playerColors[lower(name)] = colors;
    GetModPicture(name);    // A window may hold it already.
}

const ModPicture* ResourceManager::GetModPicture(const char* def, int group, int frame)
{
    if (!mayBeKnown(def))
        return NULL;
    char number[32];
    sprintf(number, "/%d_%d", group, frame);
    const std::string name = lower(def) + number;
    const TRedirects::const_iterator other = g_redirects.find(name);
    return inPlayerColors(find(other == g_redirects.end() ? name : other->second), lower(def));
}

void ResourceManager::RedirectFrame(const char* def, int frame, const char* pcx)
{
    char number[32];
    sprintf(number, "/0_%d", frame);
    if (pcx) {
        g_redirects[lower(def) + number] = lower(pcx);
        knowName(def);
    } else {
        g_redirects.erase(lower(def) + number);
    }
}

// One channel of a pixel of the screen, mixed with an 8 bit value as ERA does it, in 256ths:
//
//     screen * (256 - opacity) / 256  +  value * opacity / 256
//
// Full opacity is 255, so a solid color loses 1 of 256.
static unsigned mix(unsigned pixel, unsigned mask, int shift, unsigned value, unsigned opacity)
{
    const unsigned top = (mask >> shift) + 1;
    const unsigned old = ((pixel & mask) >> shift) * (256 / top);
    return ((old * (256 - opacity) >> 8) + (value * opacity >> 8)) * top / 256 << shift;
}

// Interface_MainMenuAPI.era 0x1000D8F0-0x1000D9E1 expands each channel of the
// backdrop to 0..255, then rounds the sum once. An opaque button keeps its colour.
static unsigned mixMenu(unsigned pixel, unsigned mask, int shift, unsigned value, unsigned opacity)
{
    const unsigned last = mask >> shift;
    const unsigned old = ((pixel & mask) >> shift) * 255 / last;
    const unsigned mixed = (old * (255 - opacity) + value * opacity + 127) / 255;
    return mixed * (last + 1) / 256 << shift;
}

void ModPicture::Draw(Bitmap16Bit* target, int x, int y, int w, int h) const
{
    Draw(0, 0, w > 0 ? w : width, h > 0 ? h : height, target->GetMap(), x, y, target->GetWidth(),
         target->GetHeight(), target->GetPitch(), false);
}

// ERA (0x46E0B4, 0x46E530) replaces these colours when it draws an object with
// a flag or a creature.
static bool specialColor(const unsigned char* pixel, int flag, unsigned char* color, int& opacity)
{
    if (flag == ModPicture::NoFlags || pixel[0] != 255 || pixel[3] != 255)
        return false;
    if (pixel[1] == 255 && !pixel[2]) {
        color[0] = color[1] = color[2] = 0;
        opacity = flag == ModPicture::NoOutline ? 0 : 255;
        return true;
    }
    if (pixel[2] != 255)
        return false;
    switch (pixel[1]) {
    case 0: opacity = 128; break;
    case 150: opacity = 96; break;
    case 100: opacity = 64; break;
    case 50: opacity = 32; break;
    default: return false;
    }
    color[0] = color[1] = color[2] = 0;
    return true;
}

// Like the frames of a .def: the source begins at the mirrored side with hflip.
void ModPicture::Draw(int sx, int sy, int sw, int sh, unsigned short* dst, int dx, int dy, int dw, int dh,
                      int dpitch, bool hflip, int flag) const
{
    const unsigned red = Bitmap16Bit::red_mask;
    const unsigned green = Bitmap16Bit::green_mask;
    const unsigned blue = Bitmap16Bit::blue_mask;
    const int redAt = firstBit(red), greenAt = firstBit(green), blueAt = firstBit(blue);
    for (int row = 0; row < sh; ++row) {
        const int from = sy + row;
        const int to = dy + row;
        if (from < 0 || from >= height || to < 0 || to >= dh)
            continue;
        unsigned short* line = reinterpret_cast<unsigned short*>(reinterpret_cast<unsigned char*>(dst) + to * dpitch);
        for (int column = 0; column < sw; ++column) {
            const int left = hflip ? width - 1 - sx - column : sx + column;
            const int at = dx + column;
            if (left < 0 || left >= width || at < 0 || at >= dw)
                continue;
            const unsigned char* pixel = &pixels[(from * width + left) * 4];
            if (blend == Solid) {
                line[at] = TPalette16::Pixel(pixel[0], pixel[1], pixel[2]);
                continue;
            }
            unsigned char color[3];
            int opacity = pixel[3];
            if (!opacity)
                continue;
            const unsigned old = line[at];
            if (blend == MenuAlpha) {
                line[at] = static_cast<unsigned short>(mixMenu(old, red, redAt, pixel[0], opacity)
                    | mixMenu(old, green, greenAt, pixel[1], opacity) | mixMenu(old, blue, blueAt, pixel[2], opacity));
                continue;
            }
            if (!specialColor(pixel, flag, color, opacity))
                memcpy(color, pixel, 3);
            else if (opacity == 255) {
                line[at] = static_cast<unsigned short>(flag);
                continue;
            }
            line[at] = static_cast<unsigned short>(mix(old, red, redAt, color[0], opacity)
                | mix(old, green, greenAt, color[1], opacity) | mix(old, blue, blueAt, color[2], opacity));
        }
    }
}
