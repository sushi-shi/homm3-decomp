// A whole file on the disk as a string, for the maps and texts of both
// editors. A path is a game path (Platform/File.h): relative to the game's
// folder, or from the root of the host's files.
#ifndef HOMM3_EDITOR_WHOLEFILE_H
#define HOMM3_EDITOR_WHOLEFILE_H

#include "Platform/Utf8.h"

#include <string>

#include "fixed_ints.h"
#include "exceptions.h"

// A file that cannot be opened, read or written; what() names it and has
// the system's reason.
class TFileFailure : public TRuntimeError {
public:
    TFileFailure(const utf8::Text& pathName, i32 error);
};

std::string readFile(const utf8::Text& pathName);
// A new file is written beside the old one and takes its place at the end, so
// that a failed save leaves the old one as it was.
void writeFile(const utf8::Text& pathName, const std::string& data);

#endif
