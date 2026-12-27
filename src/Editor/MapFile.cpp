// Reading and writing map files.
#include "Editor/common.h"

#include <errno.h>
#include <stdio.h>
#include <string.h>
#include <sstream>

#include "gzinflatebuf.h"
#include "mapformat.h"
#include "Platform/File.h"
#include "Platform/Folder.h"
#include "Editor/FormattedStdString.h"
#include "Editor/MapEditorText.h"
#include "Editor/MapFile.h"
#include "Editor/RawStream.h"

TFileFailure::TFileFailure(const std::string& pathName, i32 error) : TRuntimeError(pathName + ": " + strerror(error))
{
}

TMapDocLoadFailure::TMapDocLoadFailure() : TRuntimeError(kInvalidMapFileStr)
{
}

TMapDocInvalidFileVersion::TMapDocInvalidFileVersion(i32 version, i32 expectedVersion)
    : TMapDocLoadFailure(TFormattedStdString(kInvalidMapVersionFmtStr, version, expectedVersion)),
      _m_version(version),
      _m_expectedVersion(expectedVersion)
{
}

std::string readFile(const std::string& pathName)
{
    FILE* pFile = platform::openFile(pathName.c_str(), "rb");
    if (pFile == NULL)
        throw TFileFailure(pathName, errno);
    std::string data;
    char buffer[4096];
    size_t size;
    while ((size = fread(buffer, 1, sizeof(buffer), pFile)) > 0)
        data.append(buffer, size);
    const bool bFailed = ferror(pFile) != 0;
    const i32 error = errno;
    fclose(pFile);
    if (bFailed)
        throw TFileFailure(pathName, error);
    return data;
}

void writeFile(const std::string& pathName, const std::string& data)
{
    const std::string newPathName = pathName + ".new";
    FILE* pFile = platform::openFile(newPathName.c_str(), "wb");
    if (pFile == NULL)
        throw TFileFailure(pathName, errno);
    bool bWritten = fwrite(data.data(), 1, data.size(), pFile) == data.size();
    i32 error = errno;
    if (fclose(pFile) != 0 && bWritten) {
        bWritten = false;
        error = errno;
    }
    if (!bWritten) {
        platform::deleteFile(newPathName.c_str());
        throw TFileFailure(pathName, error);
    }
    if (!platform::replaceFile(newPathName.c_str(), pathName.c_str()))
        throw TFileFailure(pathName, errno);
}

// Read the file's format version, find the game version it belongs to and
// load the map; a version the editor does not know throws
// TMapDocInvalidFileVersion.
std::auto_ptr<TGameMap> readMap(TGameMap::TClient* pClient, std::streambuf* pStreamBuf)
{
    TRawIStream stream(pStreamBuf);
    i32 fileVersion;
    stream >> fileVersion;
    u32 version;
    bool found = false;
    for (version = GAME_VERSION_ROE; version < kNumGameVersions; version++) {
        if (fileVersion == akMapFileVersion[version]) {
            found = true;
            break;
        }
    }
    // The error message names the newest supported map format.
    if (!found)
        throw TMapDocInvalidFileVersion(fileVersion, MAP_FORMAT_SHADOW_OF_DEATH);
    return std::auto_ptr<TGameMap>(new TGameMap(pClient, EGameVersion(version), pStreamBuf, fileVersion));
}

void writeMap(const TGameMap& map, std::streambuf* pStreamBuf)
{
    TRawOStream stream(pStreamBuf);
    i32 version = akMapFileVersion[map.getVersion()];
    stream << version;
    map.save(pStreamBuf);
}

// A stream that breaks off or cannot be unpacked is no map either.
std::auto_ptr<TGameMap> unpackMap(TGameMap::TClient* pClient, const std::string& data)
{
    std::stringbuf buf(data, std::ios_base::in);
    try {
        TGzInflateBuf inflateBuf(&buf);
        return readMap(pClient, &inflateBuf);
    } catch (const TMapDocLoadFailure&) {
        throw;
    } catch (const std::exception&) {
        throw TMapDocLoadFailure();
    }
}

// The deflater writes the end of the stream when it closes.
std::string packMap(const TGameMap& map)
{
    std::stringbuf buf(std::ios_base::out);
    {
        TGzDeflateBuf deflateBuf(&buf);
        writeMap(map, &deflateBuf);
    }
    return buf.str();
}

std::auto_ptr<TGameMap> loadMap(TGameMap::TClient* pClient, const std::string& pathName)
{
    return unpackMap(pClient, readFile(pathName));
}

void saveMap(const TGameMap& map, const std::string& pathName)
{
    writeFile(pathName, packMap(map));
}
