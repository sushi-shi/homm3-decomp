// The editor's saved settings, kept in the registry. An out-of-range zoom
// resets to full size, an autosave period over an hour turns autosave off,
// and a special tile frequency over 8 returns to its default 4.
//
// Evidence: h3maped 0x492cba..0x4930c8; the file name is inferred.
#include "Editor/stdafx.h"
#include "Editor/common.h"
#include "terrain.h"

#include "va.h"
#include "Editor/Options.h"
#include "Editor/Tile.h"
#include "terrainplacement.h"

// Evidence: This object's copies of terrain.h's ten masks open its code:
// each initializer (behind its five-byte jump) builds bitset<10>(1) << K.
VA_COMPGEN(0x00492cdb, 0x27, STATIC_CTOR, kDirtMask)
VA_COMPGEN(0x00492d07, 0x27, STATIC_CTOR, kSandMask)
VA_COMPGEN(0x00492d33, 0x27, STATIC_CTOR, kGrassMask)
VA_COMPGEN(0x00492d5f, 0x27, STATIC_CTOR, kSnowMask)
VA_COMPGEN(0x00492d8b, 0x27, STATIC_CTOR, kSwampMask)
VA_COMPGEN(0x00492db7, 0x27, STATIC_CTOR, kRoughMask)
VA_COMPGEN(0x00492de3, 0x27, STATIC_CTOR, kSubterraneanMask)
VA_COMPGEN(0x00492e0f, 0x27, STATIC_CTOR, kLavaMask)
VA_COMPGEN(0x00492e3b, 0x27, STATIC_CTOR, kWaterMask)
VA_COMPGEN(0x00492e67, 0x27, STATIC_CTOR, kRockMask)

// Evidence: Address metadata for this object's .bss copies of terrain.h's
// masks, read by Clang's label pass. VC6 must see only the header's
// definitions; an extern redeclaration makes it emit a second initializer.
#ifdef __clang__
DATA(0x005a23fc) extern std::bitset<10> kDirtMask;
DATA(0x005a23f8) extern std::bitset<10> kSandMask;
DATA(0x005a23f4) extern std::bitset<10> kGrassMask;
DATA(0x005a23f0) extern std::bitset<10> kSnowMask;
DATA(0x005a23ec) extern std::bitset<10> kSwampMask;
DATA(0x005a23e8) extern std::bitset<10> kRoughMask;
DATA(0x005a23e4) extern std::bitset<10> kSubterraneanMask;
DATA(0x005a23e0) extern std::bitset<10> kLavaMask;
DATA(0x005a23dc) extern std::bitset<10> kWaterMask;
DATA(0x005a23d8) extern std::bitset<10> kRockMask;
#endif

// The registry section and value names, shared by load and save.
//
// Evidence: They sit in this object's .rdata (0x53fb3c..0x53fb94, in this
// order and 4-aligned), while the map editor's string literals sit in
// .data (/O1 implies /Gf: 933 of the image's 934 placed literals; the last
// was Colors.cpp's palette name, an array too), so they are named constant
// arrays. The names are ours: Loki's Gtk port has no registry code.
namespace {
DATA(0x0053fb3c) const char kSection[] = "Settings";
DATA(0x0053fb48) const char kZoomEntry[] = "Zoom";
DATA(0x0053fb50) const char kGridEntry[] = "Grid";
DATA(0x0053fb58) const char kPassabilityEntry[] = "Passability";
DATA(0x0053fb64) const char kAnimationEntry[] = "Animation";
DATA(0x0053fb70) const char kCyclingEntry[] = "Cycling";
DATA(0x0053fb78) const char kAutosaveEntry[] = "Autosave";
DATA(0x0053fb84) const char kSpecialTileFrequencyEntry[] = "SpecialTileFreq";

// Evidence: Initialized explicitly: the .bss lists these six after the
// object's other uninitialized data, in definition order, as it does
// explicit zeros (docs/vc6/data-layout.md).
DATA(0x005a2400) int zoomImp = eZoom100;
DATA(0x005a2404) bool bGridImp = false;
DATA(0x005a2405) bool bPassabilityImp = false;
DATA(0x005a2406) bool bAnimationImp = false;
DATA(0x005a2407) bool bCyclingImp = false;
DATA(0x005a2408) unsigned int autosaveMinutesImp = 0;
DATA(0x0058d2a8) unsigned int specialTileFrequencyImp = SOptions::kDefaultSpecialTileFrequency;
}

namespace SOptions {
DATA(0x005a23d4) const int& kZoom = zoomImp;
DATA(0x005a23d0) const bool& kGrid = bGridImp;
DATA(0x005a23cc) const bool& kPassability = bPassabilityImp;
DATA(0x005a23c8) const bool& kAnimation = bAnimationImp;
DATA(0x005a23c4) const bool& kCycling = bCyclingImp;
DATA(0x005a23c0) const unsigned int& kAutosaveMinutes = autosaveMinutesImp;
DATA(0x005a23bc) const unsigned int& kSpecialTileFrequency = specialTileFrequencyImp;

VA(0x00492edb, 0x101)
void load()
{
    CWinApp* pApp = AfxGetApp();
    zoomImp = pApp->GetProfileInt(kSection, kZoomEntry, zoomImp);
    if (zoomImp < 0 || zoomImp >= kNumZooms)
        zoomImp = eZoom100;
    bGridImp = pApp->GetProfileInt(kSection, kGridEntry, bGridImp) != 0;
    bPassabilityImp = pApp->GetProfileInt(kSection, kPassabilityEntry, bPassabilityImp) != 0;
    bAnimationImp = pApp->GetProfileInt(kSection, kAnimationEntry, bAnimationImp) != 0;
    bCyclingImp = pApp->GetProfileInt(kSection, kCyclingEntry, bCyclingImp) != 0;
    autosaveMinutesImp = pApp->GetProfileInt(kSection, kAutosaveEntry, autosaveMinutesImp);
    if (autosaveMinutesImp > kMaxAutosaveMinutes)
        autosaveMinutesImp = 0;
    specialTileFrequencyImp = pApp->GetProfileInt(kSection, kSpecialTileFrequencyEntry, specialTileFrequencyImp);
    if (specialTileFrequencyImp > TTerrainPlacementOp::s_kMaxSpecialTileFrequency)
        specialTileFrequencyImp = kDefaultSpecialTileFrequency;
}

VA(0x00492fdc, 0xa)
void setZoom(int zoom)
{
    zoomImp = zoom;
}

VA(0x00492fe6, 0xa)
void setGrid(bool bGrid)
{
    bGridImp = bGrid;
}

VA(0x00492ff0, 0xa)
void setPassability(bool bPassability)
{
    bPassabilityImp = bPassability;
}

VA(0x00492ffa, 0xa)
void setAnimation(bool bAnimation)
{
    bAnimationImp = bAnimation;
}

VA(0x00493004, 0xa)
void setCycling(bool bCycling)
{
    bCyclingImp = bCycling;
}

VA(0x0049300e, 0xa)
void setAutosaveMinutes(unsigned int minutes)
{
    autosaveMinutesImp = minutes;
}

VA(0x00493018, 0xa)
void setSpecialTileFrequency(unsigned int frequency)
{
    specialTileFrequencyImp = frequency;
}

VA(0x00493022, 0xa6)
void save()
{
    CWinApp* pApp = AfxGetApp();
    pApp->WriteProfileInt(kSection, kZoomEntry, kZoom);
    pApp->WriteProfileInt(kSection, kGridEntry, kGrid);
    pApp->WriteProfileInt(kSection, kPassabilityEntry, kPassability);
    pApp->WriteProfileInt(kSection, kAnimationEntry, kAnimation);
    pApp->WriteProfileInt(kSection, kCyclingEntry, kCycling);
    pApp->WriteProfileInt(kSection, kAutosaveEntry, kAutosaveMinutes);
    pApp->WriteProfileInt(kSection, kSpecialTileFrequencyEntry, kSpecialTileFrequency);
}
}
