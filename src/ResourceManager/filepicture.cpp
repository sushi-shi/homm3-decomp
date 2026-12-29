#pragma warning(disable: 4786) // long names of the standard containers
#include <windows.h>
#include <olectl.h>
#include "expansion.h"
#include "modpicture.h"
#include "resourcemanager.h"
#include <map>
#include <stdio.h>
#include <string>

typedef std::vector<unsigned char> Bytes;
typedef std::map<std::string, ModPicture*> TFilePictures;
static TFilePictures g_filePictures;

// The scripts name these files by a path below Data, the folders are always the
// same: pictures of a window in s\pic and those of WoG's own library.
static const struct { const char* folder; } g_pictureFolders[] = {
    { "Mods\\WoG Scripts\\Data\\s\\pic\\" }, { "Mods\\WoG\\Data\\zvs\\Lib1.res\\" },
};

static bool readFile(const std::string& path, Bytes& data)
{
    FILE* file = fopen(path.c_str(), "rb");
    if (!file)
        return false;
    fseek(file, 0, SEEK_END);
    const long size = ftell(file);
    fseek(file, 0, SEEK_SET);
    data.resize(size > 0 ? size : 0);
    const bool good = size > 0 && fread(&data[0], size, 1, file) == 1;
    fclose(file);
    return good;
}

static bool findFile(const char* name, Bytes& data)
{
    for (int i = 0; i < sizeof(g_pictureFolders) / sizeof(g_pictureFolders[0]); ++i) {
        const std::string path = std::string(g_pictureFolders[i].folder) + name;
        const char* expansion = ResourceManager::ExpansionDirectory();
        if (readFile(path, data) || (expansion && readFile(std::string(expansion) + "\\" + path, data)))
            return true;
    }
    return false;
}

// Windows reads JPEG and BMP files itself. The DLLs are loaded here so that the
// game does not need them without such a picture.
static IPicture* openPicture(const Bytes& data)
{
    typedef HRESULT (WINAPI *MakeStream)(HGLOBAL, BOOL, IStream**);
    typedef HRESULT (WINAPI *ReadPicture)(IStream*, LONG, BOOL, REFIID, void**);
    static const IID pictureId = {0x7bf80980, 0xbf32, 0x101a, {0x8b, 0xbb, 0x00, 0xaa, 0x00, 0x30, 0x0c, 0xab}};
    HMODULE ole = LoadLibraryA("ole32.dll");
    HMODULE automation = LoadLibraryA("oleaut32.dll");
    MakeStream makeStream = ole ? reinterpret_cast<MakeStream>(GetProcAddress(ole, "CreateStreamOnHGlobal")) : NULL;
    ReadPicture readPicture =
        automation ? reinterpret_cast<ReadPicture>(GetProcAddress(automation, "OleLoadPicture")) : NULL;
    HGLOBAL memory = makeStream && readPicture ? GlobalAlloc(GMEM_MOVEABLE, data.size()) : NULL;
    if (!memory)
        return NULL;
    memcpy(GlobalLock(memory), &data[0], data.size());
    GlobalUnlock(memory);
    IStream* stream = NULL;
    IPicture* picture = NULL;
    if (makeStream(memory, TRUE, &stream) == S_OK) {
        if (readPicture(stream, data.size(), FALSE, pictureId, reinterpret_cast<void**>(&picture)) != S_OK)
            picture = NULL;
        stream->Release();
    } else {
        GlobalFree(memory);
    }
    return picture;
}

static ModPicture* decode(const Bytes& data)
{
    IPicture* source = openPicture(data);
    if (!source)
        return NULL;
    ModPicture* result = NULL;
    OLE_HANDLE handle = 0;
    BITMAP shape;
    if (source->get_Handle(&handle) == S_OK &&
        GetObjectA(reinterpret_cast<HBITMAP>(handle), sizeof(shape), &shape) == sizeof(shape) &&
        shape.bmWidth > 0 && shape.bmWidth <= 4096 && shape.bmHeight > 0 && shape.bmHeight <= 4096) {
        BITMAPINFO info;
        memset(&info, 0, sizeof(info));
        info.bmiHeader.biSize = sizeof(info.bmiHeader);
        info.bmiHeader.biWidth = shape.bmWidth;
        info.bmiHeader.biHeight = -shape.bmHeight;   // the first line is the upper one
        info.bmiHeader.biPlanes = 1;
        info.bmiHeader.biBitCount = 32;
        info.bmiHeader.biCompression = BI_RGB;
        result = new ModPicture;
        result->width = shape.bmWidth;
        result->height = shape.bmHeight;
        result->pixels.resize(shape.bmWidth * shape.bmHeight * 4);
        HDC screen = GetDC(NULL);
        const int lines = GetDIBits(screen, reinterpret_cast<HBITMAP>(handle), 0, shape.bmHeight, &result->pixels[0],
                                    &info, DIB_RGB_COLORS);
        ReleaseDC(NULL, screen);
        for (size_t i = 0; i < result->pixels.size(); i += 4) {
            const unsigned char blue = result->pixels[i];
            result->pixels[i] = result->pixels[i + 2];
            result->pixels[i + 2] = blue;
            result->pixels[i + 3] = 255;
        }
        if (lines != shape.bmHeight) {
            delete result;
            result = NULL;
        }
    }
    source->Release();
    return result;
}

// Every new pixel is the mean of the old ones below it.
static void shrink(ModPicture& picture, int w, int h)
{
    const int width = picture.width;
    const int height = picture.height;
    if (width <= w && height <= h)
        return;
    if (width * h > height * w)
        h = height * w / width > 0 ? height * w / width : 1;
    else
        w = width * h / height > 0 ? width * h / height : 1;
    Bytes scaled(w * h * 4);
    unsigned char* out = &scaled[0];
    for (int y = 0; y < h; ++y) {
        const int top = y * height / h;
        const int bottom = (y + 1) * height / h;
        for (int x = 0; x < w; ++x, out += 4) {
            const int left = x * width / w;
            const int right = (x + 1) * width / w;
            int sum[4] = {0, 0, 0, 0};
            int count = 0;
            for (int row = top; row < bottom || row == top; ++row)
                for (int column = left; column < right || column == left; ++column, ++count)
                    for (int part = 0; part < 4; ++part)
                        sum[part] += picture.pixels[(row * width + column) * 4 + part];
            for (int channel = 0; channel < 4; ++channel)
                out[channel] = sum[channel] / count;
        }
    }
    picture.width = w;
    picture.height = h;
    picture.pixels.swap(scaled);
}

const ModPicture* ResourceManager::GetFilePicture(const char* name, int w, int h)
{
    char key[64];
    _snprintf(key, sizeof(key) - 1, "%dx%d %s", w, h, name);
    key[sizeof(key) - 1] = 0;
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
