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
bool Open(bool open_sprites, bool open_bitmaps, t_open_errors* errorCode);
void Close();
void Expunge();
bool Report(const char* filename);
void SetPath(const char* path);
void SetPixelFormat(u32 red_mask, u32 green_mask,
                    u32 blue_mask);
TGenericResource* GetResource(const char* name);
CSprite* GetSprite(const char* name);
font* GetFont(const char* name);
// Windows looks up palettes by name.
TPalette16* GetPalette(const char* name);
TPalette24* GetPalette24(const char* name);
::sample* GetSample(const char* name);
Bitmap816* GetBitmap816(const char* name);
// The name under which GetBitmap816 has a picture of the adventure map's frame
// as wide as the screen. Without margins, the picture's own name.
std::string ScreenWideName(const char* original);
Bitmap24Bit* GetBitmap24(const char* name);
Bitmap16Bit* GetBitmap16(const char* name);
void GetBackdrop(const char* resName, Bitmap16Bit* destBmap);
void GetBackdrop24(const char* resName, Bitmap16Bit* destBmap);
TTextResource* GetText(const char* name);
TSpreadsheetResource* GetSpreadsheet(const char* name);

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
}

#endif
