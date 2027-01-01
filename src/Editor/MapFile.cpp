// Reading and writing map files.
#include "Editor/common.h"

#include <sstream>

#include "gzinflatebuf.h"
#include "mapformat.h"
#include "Editor/FormattedStdString.h"
#include "Editor/MapEditorText.h"
#include "Editor/MapFile.h"
#include "Editor/RawStream.h"

TMapDocLoadFailure::TMapDocLoadFailure() : TRuntimeError(kInvalidMapFileStr)
{
}

TMapDocInvalidFileVersion::TMapDocInvalidFileVersion(i32 version, i32 expectedVersion)
    : TMapDocLoadFailure(TFormattedStdString(kInvalidMapVersionFmtStr, version, expectedVersion)),
      _m_version(version),
      _m_expectedVersion(expectedVersion)
{
}

// Read the file's format version, find the game version it belongs to and
// load the map; a version the editor does not know throws
// TMapDocInvalidFileVersion.
std::auto_ptr<TGameMap> readMap(TGameMap::TClient* pClient, std::streambuf* pStreamBuf,
                                const textimport::Map& text)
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
    return std::auto_ptr<TGameMap>(new TGameMap(pClient, EGameVersion(version), pStreamBuf, fileVersion, text));
}

void writeMap(const TGameMap& map, std::streambuf* pStreamBuf)
{
    TRawOStream stream(pStreamBuf);
    i32 version = akMapFileVersion[map.getVersion()];
    stream << version;
    map.save(pStreamBuf);
}

// A stream that breaks off or cannot be unpacked is no map either.
std::auto_ptr<TGameMap> unpackMap(TGameMap::TClient* pClient, const std::string& data,
                                  const std::string& path)
{
    std::stringbuf buf(data, std::ios_base::in);
    try {
        TGzInflateBuf inflateBuf(&buf);
        return readMap(pClient, &inflateBuf,
                       path.empty() ? textimport::Map::fromData(data) : textimport::Map(path));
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
    return unpackMap(pClient, readFile(pathName), pathName);
}

void saveMap(const TGameMap& map, const std::string& pathName)
{
    writeFile(pathName, packMap(map));
}
