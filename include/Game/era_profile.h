#ifndef HOMM3_ERA_PROFILE_H
#define HOMM3_ERA_PROFILE_H

#include "platform.h"

class TGzFile;

namespace Era {

// Called before resource loading or preferences. The launcher supplies
// a directory for this process. Manual starts keep the ordinary layout.
bool setupProfile();
bool preflightProfile();
const char* profileDirectory();
const char* profileConfig();

// Headers store the short game directory (games, maps, random_maps).
// Resolve it only at the filesystem boundary.
const char* fileDirectory(const char* directory);
bool savePath(char (&path)[MAX_PATH], const char* filename);

// Keep the existing slot readable until its replacement has closed.
class PendingSave {
public:
    explicit PendingSave(const char* destination);
    ~PendingSave();
    const char* path() const { return m_temp; }
    bool commit(TGzFile& file);
private:
    PendingSave(const PendingSave&);
    PendingSave& operator=(const PendingSave&);
    const char* m_destination;
    char m_temp[MAX_PATH];
};

}

#endif
