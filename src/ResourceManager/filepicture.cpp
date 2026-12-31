#include <map>
#include <stdio.h>
#include <string>
#include <vector>

#include "Platform/File.h"
#include "Platform/Picture.h"
#include "expansion.h"
#include "modpicture.h"
#include "resourcemanager.h"

typedef std::vector<u8> Bytes;
typedef std::map<std::string, ModPicture*> TFilePictures;
static TFilePictures g_filePictures;

// The scripts name these files by a path below Data, the folders are always the
// same: pictures of a window in s\pic and those of WoG's own library.
static const struct { const char* folder; } g_pictureFolders[] = {
    { "Mods\\WoG Scripts\\Data\\s\\pic\\" }, { "Mods\\WoG\\Data\\zvs\\Lib1.res\\" },
};

static bool readFile(const std::string& path, Bytes& data)
{
    FILE* file = platform::openFile(path.c_str(), "rb");
    if (!file)
        return false;
    fseek(file, 0, SEEK_END);
    const i32 size = ftell(file);
    fseek(file, 0, SEEK_SET);
    data.resize(size > 0 ? size : 0);
    const bool good = size > 0 && fread(&data[0], size, 1, file) == 1;
    fclose(file);
    return good;
}

static bool findFile(const char* name, Bytes& data)
{
    for (i32 i = 0; i < sizeof(g_pictureFolders) / sizeof(g_pictureFolders[0]); ++i) {
        const std::string path = std::string(g_pictureFolders[i].folder) + name;
        const char* expansion = ResourceManager::ExpansionDirectory();
        if (readFile(path, data) || (expansion && readFile(std::string(expansion) + "\\" + path, data)))
            return true;
    }
    return false;
}

static ModPicture* decode(const Bytes& data)
{
    platform::DecodedPicture decoded;
    if (!platform::decodePicture(data, decoded))
        return NULL;
    ModPicture* result = new ModPicture;
    result->width = decoded.width;
    result->height = decoded.height;
    result->pixels.swap(decoded.pixels);
    return result;
}

// Every new pixel is the mean of the old ones below it.
static void shrink(ModPicture& picture, i32 w, i32 h)
{
    const i32 width = picture.width;
    const i32 height = picture.height;
    if (width <= w && height <= h)
        return;
    if (width * h > height * w)
        h = height * w / width > 0 ? height * w / width : 1;
    else
        w = width * h / height > 0 ? width * h / height : 1;
    Bytes scaled(w * h * 4);
    u8* out = &scaled[0];
    for (i32 y = 0; y < h; ++y) {
        const i32 top = y * height / h;
        const i32 bottom = (y + 1) * height / h;
        for (i32 x = 0; x < w; ++x, out += 4) {
            const i32 left = x * width / w;
            const i32 right = (x + 1) * width / w;
            i32 sum[4] = {0, 0, 0, 0};
            i32 count = 0;
            for (i32 row = top; row < bottom || row == top; ++row)
                for (i32 column = left; column < right || column == left; ++column, ++count)
                    for (i32 part = 0; part < 4; ++part)
                        sum[part] += picture.pixels[(row * width + column) * 4 + part];
            for (i32 channel = 0; channel < 4; ++channel)
                out[channel] = sum[channel] / count;
        }
    }
    picture.width = w;
    picture.height = h;
    picture.pixels.swap(scaled);
}

const ModPicture* ResourceManager::GetFilePicture(const char* name, i32 w, i32 h)
{
    char box[32];
    sprintf(box, "%dx%d ", w, h);
    const std::string key = std::string(box) + name;
    TFilePictures::iterator found = g_filePictures.find(key);
    if (found != g_filePictures.end())
        return found->second;
    Bytes data;
    ModPicture* picture = findFile(name, data) ? decode(data) : NULL;
    if (picture)
        shrink(*picture, w, h);
    g_filePictures[key] = picture;
    return picture;
}

void ResourceManager::CloseFilePictures()
{
    for (TFilePictures::iterator i = g_filePictures.begin(); i != g_filePictures.end(); ++i)
        delete i->second;
    g_filePictures.clear();
}
