#ifndef HOMM3_RESOURCEMANAGER_H
#define HOMM3_RESOURCEMANAGER_H

#include "resource.h"
#include "csprite.h"
#include "sample.h"

class CSprite;
class font;
class resource;
class sample;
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
extern bool SaturatedGraphicsEasterEgg;
enum t_open_errors { openErrorGeneric = 0, openErrorRequiredArchive = 1 };

void RemapGraphics();
void SaturateGraphics();
bool Open(bool open_sprites, bool open_bitmaps, int* errorCode);
void Close();
void Expunge();
bool Report(const char* filename);
void SetPath(const char* path);
void SetPixelFormat(unsigned long red_mask, unsigned long green_mask,
                    unsigned long blue_mask);
TGenericResource* GetResource(const char* name);
CSprite* GetSprite(const char* name);
font* GetFont(const char* name);
TPalette24* GetPalette24(const char* name);
sample* GetSample(const char* name);
Bitmap816* GetBitmap816(const char* name);
Bitmap24Bit* GetBitmap24(const char* name);
Bitmap16Bit* GetBitmap16(const char* name);
void GetBackdrop(const char* resName, Bitmap16Bit* destBmap);
TTextResource* GetText(const char* name);
TSpreadsheetResource* GetSpreadsheet(const char* name);
void AddToCache(resource* r);
resource* GetFromCache(const char* name);

inline void Dispose(resource* kill) { kill->dispose(); }

inline void Dispose(sample* sam)
{
    if (sam)
        sam->dispose();
}

inline void Dispose(CSprite* kill) { kill->dispose(); }

inline void del_Spr_from_Cache() {}

LODFile* PointToSpriteResource(const char* name);
LODFile* PointToBitmapResource(const char* name);

int ReadFromBitmapResource(LODFile* resource, void* data, int numBytes);
int GetBitmapResourceSize(const char* name);

resource* GetFromCache(const char* name);
}

// Role-based name for Complete's common missing-resource reporter. No
// explicit calling convention: the game's thirteen getter call sites pass
// registers, the editor's push the arguments.
void reportMissingTypedResource(const char* caller,
                                int resourceType,
                                const char* resourceName);

void reportMissingSpriteResource(const char* caller,
                                 int resourceType,
                                 const char* resourceName);

#endif
