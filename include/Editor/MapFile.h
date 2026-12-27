// Map files on the disk. A map file is one gzip stream (gzinflatebuf.h):
//
//     long   format version: 14 Restoration of Erathia, 21 Armageddon's
//            Blade, 28 Shadow of Death (akMapFileVersion)
//     ...    the map
//
// A path is a game path (Platform/File.h): relative to the game's folder, or
// from the root of the host's files.
#ifndef HOMM3_EDITOR_MAPFILE_H
#define HOMM3_EDITOR_MAPFILE_H

#include <memory>
#include <streambuf>
#include <string>

#include "fixed_ints.h"
#include "exceptions.h"
#include "Editor/GameMap.h"

// A file that cannot be opened, read or written; what() names it and has
// the system's reason.
class TFileFailure : public TRuntimeError {
public:
    TFileFailure(const std::string& pathName, i32 error);
};

// A map file that is no map. what() of both is the editor's own message.
class TMapDocLoadFailure : public TRuntimeError {
public:
    TMapDocLoadFailure();

protected:
    explicit TMapDocLoadFailure(const std::string& message) : TRuntimeError(message) {}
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

// A whole file. A new file is written beside the old one and takes its place
// at the end, so that a failed save leaves the old one as it was.
std::string readFile(const std::string& pathName);
void writeFile(const std::string& pathName, const std::string& data);

// The unpacked stream, for the document, the random maps and the tests.
std::auto_ptr<TGameMap> readMap(TGameMap::TClient* pClient, std::streambuf* pStreamBuf);
void writeMap(const TGameMap& map, std::streambuf* pStreamBuf);

// The same, packed as a map file holds it.
std::auto_ptr<TGameMap> unpackMap(TGameMap::TClient* pClient, const std::string& data);
std::string packMap(const TGameMap& map);

std::auto_ptr<TGameMap> loadMap(TGameMap::TClient* pClient, const std::string& pathName);
void saveMap(const TGameMap& map, const std::string& pathName);

#endif
