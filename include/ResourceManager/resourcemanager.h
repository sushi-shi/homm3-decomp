#ifndef HOMM3_RESOURCEMANAGER_H
#define HOMM3_RESOURCEMANAGER_H

#include "Platform/Utf8.h"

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
bool Report(utf8::View filename);
void SetPath(utf8::View path);
void SetPixelFormat(u32 red_mask, u32 green_mask,
                    u32 blue_mask);
TGenericResource* GetResource(utf8::View name);
CSprite* GetSprite(utf8::View name);
font* GetFont(utf8::View name);
// Windows looks up palettes by name.
TPalette16* GetPalette(utf8::View name);
TPalette24* GetPalette24(utf8::View name);
::sample* GetSample(utf8::View name);
Bitmap816* GetBitmap816(utf8::View name);
Bitmap24Bit* GetBitmap24(utf8::View name);
Bitmap16Bit* GetBitmap16(utf8::View name);
void GetBackdrop(utf8::View resName, Bitmap16Bit* destBmap);
void GetBackdrop24(utf8::View resName, Bitmap16Bit* destBmap);
TTextResource* GetText(utf8::View name);
TSpreadsheetResource* GetSpreadsheet(utf8::View name);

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
bool SelectLanguageArchive(utf8::View path);

// A copy of a font of the language archive at path or, for NULL, of the
// game's own archives, whatever language is selected. NULL if it is not there.
font* LoadFontOf(utf8::View path, utf8::View name);
// The same for the bytes of a text file. False if it is not there.
bool ReadTextOf(utf8::View path, utf8::View name, utf8::Text& data);

LODFile* PointToSpriteResource(utf8::View name);
LODFile* PointToBitmapResource(utf8::View name);

i32 ReadFromResource(LODFile* resource, void* data, i32 numBytes);
// Return the uncompressed size from the current bitmap archives.
i32 GetBitmapResourceSize(utf8::View name);
}

#endif
