// The editor's saved settings, kept in the registry. An out-of-range zoom
// resets to full size, an autosave period over an hour turns autosave off,
// and a special tile frequency over 8 returns to its default 4.
#include "Editor/stdafx.h"
#include "Editor/common.h"
#include "terrain.h"

#include "va.h"
#include "Editor/Options.h"
#include "Editor/Tile.h"
#include "terrainplacement.h"

// The registry section and value names, shared by load and save.
namespace {
const char kSection[] = "Settings";
const char kZoomEntry[] = "Zoom";
const char kGridEntry[] = "Grid";
const char kPassabilityEntry[] = "Passability";
const char kAnimationEntry[] = "Animation";
const char kCyclingEntry[] = "Cycling";
const char kAutosaveEntry[] = "Autosave";
const char kSpecialTileFrequencyEntry[] = "SpecialTileFreq";

int zoomImp = eZoom100;
bool bGridImp = false;
bool bPassabilityImp = false;
bool bAnimationImp = false;
bool bCyclingImp = false;
unsigned int autosaveMinutesImp = 0;
unsigned int specialTileFrequencyImp = SOptions::kDefaultSpecialTileFrequency;
}

namespace SOptions {
const int& kZoom = zoomImp;
const bool& kGrid = bGridImp;
const bool& kPassability = bPassabilityImp;
const bool& kAnimation = bAnimationImp;
const bool& kCycling = bCyclingImp;
const unsigned int& kAutosaveMinutes = autosaveMinutesImp;
const unsigned int& kSpecialTileFrequency = specialTileFrequencyImp;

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

void setZoom(int zoom)
{
    zoomImp = zoom;
}

void setGrid(bool bGrid)
{
    bGridImp = bGrid;
}

void setPassability(bool bPassability)
{
    bPassabilityImp = bPassability;
}

void setAnimation(bool bAnimation)
{
    bAnimationImp = bAnimation;
}

void setCycling(bool bCycling)
{
    bCyclingImp = bCycling;
}

void setAutosaveMinutes(unsigned int minutes)
{
    autosaveMinutesImp = minutes;
}

void setSpecialTileFrequency(unsigned int frequency)
{
    specialTileFrequencyImp = frequency;
}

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
