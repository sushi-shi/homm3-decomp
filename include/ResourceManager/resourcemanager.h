#ifndef HOMM3_RESOURCEMANAGER_H
#define HOMM3_RESOURCEMANAGER_H

#include "va.h"

#include <memory>

#include "resource.h"
#include "sample.h"

class CSprite;
class font;
class TPalette24;
class LODFile;

// Dreamcast: ResourceManager::GetSprite and GetFont - the namespace-level
// resource acquisition (retail bodies 0x55c7b0 / 0x55bb00, fastcall
// under /Gr; called by the button ctors).
class Bitmap816;
class Bitmap24Bit;
class Bitmap16Bit;
class TPalette16;
class TSpreadsheetResource;
class TTextResource;
class TGenericResource;
template<class T> class TAutoArrayPtr;

namespace ResourceManager {
// Claimed by resourcemanager.obj; the adventure-map phisher-price command
// toggles it before selecting the palette transform. Loki h3maped exports
// it as ResourceManager::SaturatedGraphicsEasterEgg (1 byte, 0x8420728).
extern bool SaturatedGraphicsEasterEgg;  // retail 0x69e5b0
// Retail exception type name is ResourceManager::t_open_errors on Windows
// and Mac; the archive opener catches this shared domain in open().
enum t_open_errors { openErrorGeneric = 0, openErrorRequiredArchive = 1 };

void RemapGraphics();
void SaturateGraphics();
// SoD's jump to 0x640670 lies between two bucket 3402 anchors.
// With __cdecl the caught enum pointer gives 3402 and int* gives 975.
bool Open(bool open_sprites, bool open_bitmaps, t_open_errors* errorCode);
void Close();
void Expunge();
bool Report(const char* filename);
void SetPath(const char* path);
void SetPixelFormat(unsigned long red_mask, unsigned long green_mask,
                    unsigned long blue_mask);             // 0x55a6b0
// Dreamcast resourcemanager.cpp:438 and Loki h3maped 0x0818e828; nothing
// calls it, so no Complete image keeps its body.
TGenericResource* GetResource(const char* name);
CSprite* GetSprite(const char* name);
font* GetFont(const char* name);
// Dreamcast and retail oldmain load the same Players.pal through the 24-bit
// sibling immediately after the two TPalette16 loads (retail 0x55b470).
TPalette24* GetPalette24(const char* name);
sample* GetSample(const char* name);
bool GetSoundFile(const char* localName, TAutoArrayPtr<char>& data, int* size);
// Retail body 0x55a800 (bitmapBorder::SetImage's loader).
Bitmap816* GetBitmap816(const char* name);
Bitmap24Bit* GetBitmap24(const char* name);
Bitmap16Bit* GetBitmap16(const char* name);
void GetBackdrop(const char* resName, Bitmap16Bit* destBmap);
void GetBackdrop24(const char* resName, Bitmap16Bit* destBmap);
TTextResource* GetText(const char* name);
TSpreadsheetResource* GetSpreadsheet(const char* name);
void AddToCache(resource* r);
// Dreamcast resourcemanager.cpp:2377; expanded by Complete's cache getters.
resource* GetFromCache(const char* name);

// SoD 3.1 /Od 0x426790 dispatches virtually for all resources, including
// sprites and samples. Its single incremental jump fits the resource*
// signature. Dreamcast has separate overloads for its sequence and
// sound caches. Windows callers guard optional samples themselves.
DC_ADDRESS(0x122530, 0x90)
DC_LOC(2141, 52)  // resourcemanager.cpp
inline void Dispose(resource* kill) { kill->Dispose(); }

// Older DC resourcemanager.cpp:2280 had the cache sweep.
// Complete has no cache-sweep work in the selection teardown; the original
// call stays, with the empty helper visible across translation units.
DC_ADDRESS(0x1226d4, 0x1d6)
DC_LOC(2280, 71)  // resourcemanager.cpp
inline void del_Spr_from_Cache() {}

LODFile* PointToSpriteResource(const char* name);
LODFile* PointToBitmapResource(const char* name);

int ReadFromBitmapResource(LODFile* resource, void* data, int numBytes);
// Retail 0x55d070 walks the active context's bitmap LOD list until
// getItemIndex finds the named entry, then returns that entry's +0x14 size.
int GetBitmapResourceSize(const char* name);

}

// Role-based name for Complete's common missing-resource reporter at
// retail 0x559510. No explicit calling convention: the game's thirteen
// getter call sites pass registers (/Gr), the editor's push the arguments
// (h3maped 0x4dc3d6). Its body is reconstructed; no PC symbol source
// survives, so the source name remains explicitly provisional. It has
// ordinary C++ linkage: extern "C" would suppress VC6's exception cleanup
// in both reporters, where retail has the fs:[0] registration and unwind
// states.
void reportMissingTypedResource(const char* caller,
                                int resourceType,
                                const char* resourceName);

// Complete's sprite-family counterpart, with the same calling convention;
// the PC symbol name is provisional because this helper has no Dreamcast
// identity.
void reportMissingSpriteResource(const char* caller,
                                 int resourceType,
                                 const char* resourceName);

#endif  /* HOMM3_RESOURCEMANAGER_H */
