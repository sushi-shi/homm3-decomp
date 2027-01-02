// Map files on the disk. A map file is one gzip stream (gzinflatebuf.h):
//
//     long   format version: 14 Restoration of Erathia, 21 Armageddon's
//            Blade, 28 Shadow of Death (akMapFileVersion)
//     ...    the map
#ifndef HOMM3_EDITOR_MAPFILE_H
#define HOMM3_EDITOR_MAPFILE_H

#include "Platform/Utf8.h"

#include <memory>
#include <streambuf>
#include <string>

#include "fixed_ints.h"
#include "exceptions.h"
#include "Editor/GameMap.h"
#include "Editor/WholeFile.h"

// A map file that is no map. what() of both is the editor's own message.
class TMapDocLoadFailure : public TRuntimeError {
public:
    TMapDocLoadFailure();

protected:
    explicit TMapDocLoadFailure(const utf8::Text& message) : TRuntimeError(message) {}
};

// A map file of a format the editor does not know.
class TMapDocInvalidFileVersion : public TMapDocLoadFailure {
public:
    TMapDocInvalidFileVersion(i32 version, i32 expectedVersion);

    i32 getVersion() const { return _m_version; }
    i32 getExpectedVersion() const { return _m_expectedVersion; }

private:
    i32 _m_version;
    i32 _m_expectedVersion;
};

// The unpacked stream, for the document, the random maps and the tests.
std::auto_ptr<TGameMap> readMap(TGameMap::TClient* pClient, std::streambuf* pStreamBuf,
                                const textimport::Map& text);
void writeMap(const TGameMap& map, std::streambuf* pStreamBuf);

// The same, packed as a map file holds it.
std::auto_ptr<TGameMap> unpackMap(TGameMap::TClient* pClient, const std::string& data,
                                  const utf8::Text& path = {});
std::string packMap(const TGameMap& map);

std::auto_ptr<TGameMap> loadMap(TGameMap::TClient* pClient, const utf8::Text& pathName);
void saveMap(const TGameMap& map, const utf8::Text& pathName);

#endif
