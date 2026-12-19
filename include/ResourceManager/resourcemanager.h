#ifndef HOMM3_RESOURCEMANAGER_H
#define HOMM3_RESOURCEMANAGER_H

#include "va.h"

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
extern bool SaturatedGraphicsEasterEgg;  // retail 0x69e5b0
// Open distinguishes a missing required archive from other failures.
enum t_open_errors { openErrorGeneric = 0, openErrorRequiredArchive = 1 };

void RemapGraphics();
void SaturateGraphics();
// Evidence: The SoD jump to 0x640670 takes a t_open_errors pointer.
bool Open(bool open_sprites, bool open_bitmaps, t_open_errors* errorCode);
void Close();
void Expunge();
bool Report(const char* filename);
void SetPath(const char* path);
void SetPixelFormat(unsigned long red_mask, unsigned long green_mask,
                    unsigned long blue_mask);             // 0x55a6b0
TGenericResource* GetResource(const char* name);
CSprite* GetSprite(const char* name);
font* GetFont(const char* name);
// Windows looks up palettes by name. Dreamcast takes an additional flag.
TPalette16* GetPalette(const char* name);
TPalette24* GetPalette24(const char* name);
sample* GetSample(const char* name);
Bitmap816* GetBitmap816(const char* name);
Bitmap24Bit* GetBitmap24(const char* name);
Bitmap16Bit* GetBitmap16(const char* name);
void GetBackdrop(const char* resName, Bitmap16Bit* destBmap);
void GetBackdrop24(const char* resName, Bitmap16Bit* destBmap);
TTextResource* GetText(const char* name);
TSpreadsheetResource* GetSpreadsheet(const char* name);

// Callers check optional samples before releasing them.
//
// Evidence: SoD 0x426790 dispatches virtually for all resource types.
DC_ADDRESS(0x122530, 0x90)
DC_LOC(2141, 52)  // resourcemanager.cpp
inline void Dispose(resource* kill) { kill->Dispose(); }

LODFile* PointToSpriteResource(const char* name);
LODFile* PointToBitmapResource(const char* name);

int ReadFromResource(LODFile* resource, void* data, int numBytes);
// Return the uncompressed size from the current bitmap archives.
int GetBitmapResourceSize(const char* name);

}

#endif  /* HOMM3_RESOURCEMANAGER_H */
