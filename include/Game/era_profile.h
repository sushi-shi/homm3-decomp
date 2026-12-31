#ifndef HOMM3_ERA_PROFILE_H
#define HOMM3_ERA_PROFILE_H

#include <stddef.h>
#include <string>

class TGzFile;

namespace Era {

// The player's folder (HOMM3_USER_DATA) is the profile. Its era.cfg lists the
// chosen scripts, and without that file the game is plain Complete. Saved
// games, settings and era.log lie there as they do without ERA, so every path
// here is a game path (Platform/File.h) such as ".\\era.log".
//
//     <profile>/era.cfg         the chosen scripts, read only
//              /era.log         what the scripts report
//              /playing.lock    held while the game runs
//              /Games, /random_maps, registry.reg ...
extern const char* const ProfileConfig;

// Called before resource loading or preferences. With H3ERA_PROFILE, which the
// launcher sets, the game holds the profile's playing.lock until it ends.
// False if another game holds it.
bool setupProfile();
char profileIdCharacter(unsigned total, bool initial, bool installed);
bool preflightProfile();
// Read-only queries for the selected profile before the map starts.
// An active menu leaves the current scenario and its game rolls alone.
bool prepareMenu();
void closeMenu();
unsigned menuRevision();
// Seed the save and load windows once, after a successful ERA preflight.
void markFreshestSavegame();
// Whether the runtime of the scripts is open.
bool running();
// Whether the profile had an era.cfg when the game started. It stays so for the
// whole process.
bool moddedProfile();
// A version 43 save with no rule selection overrides a configured profile
// until it is closed. The menu then uses the profile's patches again.
void loadPlainScenario();
bool profilePatches();
bool useEraRolls();
// The whole of a small file. False if it cannot be read.
bool readFile(const char* path, std::string& data);
// Writes a new file and puts it in the place of the old one, which stays if that fails.
bool replaceFile(const char* path, const std::string& data);

// The path of a saved game. False for a name with a folder in it, or one that does not fit.
bool savePath(char* path, size_t size, const char* filename);
template<size_t Size> bool savePath(char (&path)[Size], const char* filename)
{
    return savePath(path, Size, filename);
}

// Keep the existing slot readable until its replacement has closed.
class PendingSave {
public:
    explicit PendingSave(const char* destination);
    ~PendingSave();
    const char* path() const { return m_temp.c_str(); }
    bool commit(TGzFile& file);
private:
    PendingSave(const PendingSave&);
    PendingSave& operator=(const PendingSave&);
    std::string m_destination, m_temp;
};

}

#endif
