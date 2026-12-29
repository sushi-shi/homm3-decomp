#ifndef HOMM3_ERA_PROFILE_H
#define HOMM3_ERA_PROFILE_H

#include "platform.h"
#include <string>

class TGzFile;

namespace Era {

// Called before resource loading or preferences. The launcher supplies
// a directory for this process. Manual starts keep the ordinary layout.
bool setupProfile();
char profileIdCharacter(unsigned total, bool initial, bool installed);
// Acquire the game instance after the profile's own lock. The caller closes the handle.
HANDLE createGameEvent();
// Gives the profile free for another process.
void closeProfile();
bool preflightProfile();
// Read-only queries for the selected profile before the map starts.
// An active menu leaves the current scenario and its game rolls alone.
bool prepareMenu();
void closeMenu();
unsigned menuRevision();
bool ruleProfile();
int menuOption(int number);
// Seed the save and load windows once, after a successful ERA preflight.
void markFreshestSavegame();
// Whether the runtime of the scripts is open.
bool running();
const char* profileDirectory();
const char* profileConfig();
// Fast path while the menu is open and there is no scenario runtime.
bool moddedProfile();
// A version 43 save with no rule selection overrides a configured profile
// until it is closed. The menu then uses the profile's patches again.
void loadPlainScenario();
bool profilePatches();
bool useEraRolls();
// The folder of the program with EraLuau.dll and era.pack, and the file with the chosen
// scripts. False without ERA.
bool findProfile(char (&folder)[MAX_PATH], char (&config)[MAX_PATH]);
// The whole of a small file. False if it cannot be read.
bool readFile(const char* path, std::string& data);
// Writes a new file and puts it in the place of the old one, which stays if that fails.
// The list of the scripts is held against other programs, not against the game itself.
bool replaceFile(const char* path, const std::string& data);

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
