#ifndef HOMM3_RESOURCEMANAGER_H
#define HOMM3_RESOURCEMANAGER_H

#include <string>

#include "fixed_ints.h"
#include "resource.h"
#include "sample.h"

class CSprite;
class font;
class TPalette24;
class LODFile;

class Bitmap816;
class Bitmap24Bit;
class Bitmap16Bit;
class TPalette16;
class TSpreadsheetResource;
class TTextResource;
class TGenericResource;

namespace ResourceManager {
// The phisher-price command toggles the palette transform.
extern bool SaturatedGraphicsEasterEgg;
// Open distinguishes a missing required archive from other failures.
enum t_open_errors { openErrorGeneric = 0, openErrorRequiredArchive = 1 };

void RemapGraphics();
void SaturateGraphics();
// With skipMissing an archive that cannot be opened is left closed and
// its files are looked for elsewhere (the override folders).
bool Open(bool open_sprites, bool open_bitmaps, t_open_errors* errorCode,
          bool skipMissing = false);
void Close();
void Expunge();
bool Report(const char* filename);
void SetPath(const char* path);
void SetPixelFormat(u32 red_mask, u32 green_mask,
                    u32 blue_mask);
TGenericResource* GetResource(const char* name);
CSprite* GetSprite(const char* name);
// Keep a sprite made in memory under its name, at most 15 characters, for
// GetSprite to find. It stays until the resource manager closes.
void AddSprite(CSprite* sprite);
// Whether a resource of the name is loaded.
bool IsCached(const char* name);
bool HasFont(const char* name);
font* GetFont(const char* name);
// Windows looks up palettes by name.
TPalette16* GetPalette(const char* name);
TPalette24* GetPalette24(const char* name);
::sample* GetSample(const char* name);
Bitmap816* GetBitmap816(const char* name);
Bitmap24Bit* GetBitmap24(const char* name);
Bitmap16Bit* GetBitmap16(const char* name);
void GetBackdrop(const char* resName, Bitmap16Bit* destBmap);
void GetBackdrop24(const char* resName, Bitmap16Bit* destBmap);
TTextResource* GetText(const char* name);
TSpreadsheetResource* GetSpreadsheet(const char* name);
// A spreadsheet in a file of its own, cached under its path; NULL when
// the file cannot be read.
TSpreadsheetResource* GetSpreadsheetFile(const char* path);
// Whether GetSpreadsheet finds the table.
bool HasSheet(const char* name);

// An optional resource can be absent. Check before virtual dispatch.
inline void Dispose(resource* item)
{
    if (item)
        item->Dispose();
}

// Search the language archive at path before the game's archives, or no
// language archive for NULL. Each cached resource that the previous or
// the new archive holds is reloaded in place. False if path cannot be
// opened; the selection then stays as it was.
bool SelectLanguageArchive(const char* path);

// A copy of a font of the language archive at path or, for NULL, of the
// game's own archives, whatever language is selected. NULL if it is not there.
font* LoadFontOf(const char* path, const char* name);
// The same for the bytes of a text file. False if it is not there.
bool ReadTextOf(const char* path, const char* name, std::string& data);

LODFile* PointToSpriteResource(const char* name);
LODFile* PointToBitmapResource(const char* name);

i32 ReadFromResource(LODFile* resource, void* data, i32 numBytes);
// Return the uncompressed size from the current bitmap archives.
i32 GetBitmapResourceSize(const char* name);

// Resource folders: files that replace the game's resources of the same
// name, or add new ones (the HD data folder's Common, language, edition
// and pack folders). Only the file name counts; a folder added later
// wins. Every loader asks them before the Data folder and the archives,
// the archives themselves included. GetBitmap816 and GetBitmap16 first
// take a .bmp with the stem of the requested name: an uncompressed 8-bit
// picture for GetBitmap816, a 24-bit one for GetBitmap16. While the mods are
// open (expansion.h), their file or picture of the same name comes first: it
// was made for the rules.
//
//     GetBitmap816("GARRIPOP.pcx")
//         cache -> GARRIPOP.bmp in a resource folder -> GARRIPOP.pcx in a
//         resource folder, else in Data -> the bitmap archives
//
// AddOverrideFolder registers each file of the folder (not its
// subfolders) and returns how many it found.
i32 AddOverrideFolder(const char* folder);
void AddOverrideFile(const char* name, const char* path);
// The replacement file of a resource name, or NULL. It does not say whether a
// mod has the name too.
const char* FindOverrideFile(const char* name);
// An 8-bit .bmp of the resource folders as a picture of its own, not
// cached and named fileName; NULL when there is none.
Bitmap816* LoadOverrideBitmap816(const char* fileName);

// The HD edition's visible corrections in the code the game shares with
// the editors: the exchanged frames of three sprites (GetSprite), the
// highlight of text that wraps (font::DrawBoundedString) and the decimal
// comma in the hero class table (herodefs.cpp). The game turns them on
// once at start-up when it has the HD data folder; the editors leave them
// off.
void SetHDCorrections(bool on);
bool HDCorrections();
}

#endif
