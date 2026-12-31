#ifndef HOMM3_ERA_MAPS_H
#define HOMM3_ERA_MAPS_H

#include <string>
#include <vector>

class CSprite;
class TAbstractFile;
struct type_point;

namespace Era {
// The search order for loose campaigns and the WoG tutorial. Only
// a filename goes into campaign and tutorial saves. Returns true if
// the list includes mod folders.
bool mapFolders(std::vector<std::string>& folders);
std::string tutorialFolder();
void showMapStartError();
// Check each actual placement. A campaign may have unused placeholders.
bool checkStartingHeroSlot(int owner);
bool checkStartingHeroPool(int owner, int count);
// The two typed map cheats and the Reveal command of the cheat menu.
enum MapCheat { RevealCheat, HideCheat, MenuRevealCheat };
void cheatVisibility(MapCheat command);
// Maps of 180, 216 and 252 squares ("XXL.era"). The small map has 144 pixels, fewer than
// such a map has squares, so several squares share a pixel:
//
//     squares   0 1 2 3 4 5 6 7 ...        252 squares on 144 pixels
//     pixel     0 0 1 1 2 2 3 4 ...
bool hugeMap();
int radarPixel(int square, int pixels, int squares);
// Pixels for a square, for the place of the frame.
float radarScale(int pixels, int squares);
// The same for a click, which goes from the pixel back to the square.
float radarDivisor(int pixels, int squares);
// Clamp a view-world drag while the result is still a full-width coordinate.
int radarOrigin(int pointer, int first, int pixels, float divisor, int squares, int visible);
// The letters of a size in the list of maps, or NULL for a size of the game.
const char* sizeLetters(int size);
// The picture for a size that the game does not know: "all sizes", unless the mods bring
// pictures for the sizes above 144.
int sizeFrames(const CSprite* icons);
int sizeFrame(int size, int frames);
// "RMG_CustomizeObjectProperties.era" (0x10017700) puts three buttons more into both panels
// of the scenario window, in the place of the words before the first one:
//
//     game     (words)    [ S ][ M ][ L ][XL ][all]
//     ERA      [ S ][ M ][ L ][XL ][ H ][XH ][ G ][all]
//
// False without the mods or without their pictures.
bool moreSizes(int frames);
// Whether a button of the list of maps shows a size: 36 to 252, or 0 for all maps. With the
// mods each button takes the sizes above the one before it, and the last all larger ones.
bool sizeShown(int size, int button, bool more);
// "72x72" for the text below the picture of the size, empty for 0.
std::string sizeText(int size);

// "Extended Object Limits.era": what a map can have. The game allows 64 boats and 400
// events and Pandora's Boxes, and one byte for the counts in a saved game.
int boatLimit();
int boxLimit();
// Whether a game is saved as SAVE_FORMAT_WIDE_POOLS.
bool wideSave();
// The plugin allows at most 65535 of each kind even when the file has four bytes.
// The reader returns -1 for a truncated or out-of-range count.
int readCount(TAbstractFile* file, int saveVersion);
bool writeCount(TAbstractFile* file, int count);

// The game has pools for eight kinds of two-way monoliths. WoG's editor and its random maps
// have sixteen, and "RMG_CustomizeObjectProperties.era" gives each further kind a pool:
//
//   kind   0 .. 7             8 .. 32767
//          two_way_liths      s_liths
// Both go through game::addLith and game::get_liths.
void clearLiths();
// In a saved game of version 43, behind the pools of the game:
//
//   kinds (4) | kind (4)  count (4)  squares (4 each) | kind ...
bool saveLiths(TAbstractFile* file);
bool loadLiths(TAbstractFile* file);
// For an older saved game. The port that wrote it had eight pools as well, and what went past
// them stood in the pools behind, those of the one-way exits:
//
//   kind   0 .. 7           8 .. 15
//          two-way pools    exits[0] .. exits[7]
void findLiths(std::vector<type_point>* exits);

// The version of a map after its first four bytes are read. A protected map has filler
// there, which this skips; its version is MAP_FORMAT_WAKE_OF_GODS afterwards.
int mapVersion(TAbstractFile* file, int version);
int unprotect(TAbstractFile* file, unsigned int version);
// Whether the game with the mods plays this version, which the game alone does not know.
bool wogMap(int version);
// The picture for the map version in a scenario or save, or -1 for the game's own versions.
int versionFrame(int version, const CSprite* icons);
// Whether a map brings rules in the language of ERA's scripts. The port cannot run them.
bool ownScripts(const char* directory, const char* file);
const char* ownScriptsNote();
// Asks before such a map starts. False: back to the list.
bool acceptOwnScripts(const char* directory, const char* file);
// Writes it to the log for a map that begins without that question, as in a campaign.
void reportOwnScripts();
}

#endif
