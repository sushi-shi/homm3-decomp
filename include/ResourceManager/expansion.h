#ifndef HOMM3_EXPANSION_H
#define HOMM3_EXPANSION_H

class TSpreadsheetResource;

namespace ResourceManager {
// The optional expansion is a separate archive. Its spreadsheets must not
// mask the base game tables used by the stock loaders. Caller owns the sheet.
void SetExpansionDirectory(const char* root);
const char* ExpansionDirectory();
bool OpenExpansion();
TSpreadsheetResource* ExpansionSheet(const char* name);
TSpreadsheetResource* EraScriptsSheet(const char* name);
}
#endif
