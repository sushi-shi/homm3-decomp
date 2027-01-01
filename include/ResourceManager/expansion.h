#ifndef HOMM3_EXPANSION_H
#define HOMM3_EXPANSION_H

class TSpreadsheetResource;
class CSprite;

namespace ResourceManager {
// The optional expansion is a separate archive. Its spreadsheets must not
// mask the base game tables used by the stock loaders. Caller owns the sheet.
void SetExpansionDirectory(const char* root);
const char* ExpansionDirectory();
bool OpenExpansion();
bool ExpansionOpen();
// The windows and pictures that the other mods bring. An archive that is not
// installed stays closed; the window that needs it reports the missing name.
void OpenMods();
bool ModsOpen();
// Test the active sound directories without playing or decoding a sample.
bool HasSample(const char* name);
// Skill sheets of Advanced Classes. They add Master and Grandmaster frames
// and are called acskil82.def, acskil44.def and acskil32.def, because the
// game keeps its own ones in memory. The archive also holds the animations
// Meteor.def and Implosion.def and the mod's tables.
bool OpenClassSheets();
CSprite* TrainerEventMarker();
TSpreadsheetResource* ClassTable(const char* name);
// Read the mounted archive without enabling the class animations or sounds.
TSpreadsheetResource* PreviewClassTable(const char* name);
TSpreadsheetResource* ExpansionSheet(const char* name);
TSpreadsheetResource* EraScriptsSheet(const char* name);
}
#endif
