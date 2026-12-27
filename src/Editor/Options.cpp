// The editor's saved settings, kept where the game keeps its own, under the
// key the original editor has in the registry. An out-of-range zoom
// resets to full size, an autosave period over an hour turns autosave off,
// and a special tile frequency over 8 returns to its default 4.
#include "Editor/common.h"
#include "terrain.h"

#include "Platform/Settings.h"
#include "Editor/Options.h"
#include "Editor/Tile.h"
#include "terrainplacement.h"

// The key and the value names, shared by load and save.
namespace {
const char kKey[] = "SOFTWARE\\New World Computing\\Heroes of Might and Magic\xae III Map Editor\\Settings";
const char kZoomEntry[] = "Zoom";
const char kGridEntry[] = "Grid";
const char kPassabilityEntry[] = "Passability";
const char kAnimationEntry[] = "Animation";
const char kCyclingEntry[] = "Cycling";
const char kAutosaveEntry[] = "Autosave";
const char kSpecialTileFrequencyEntry[] = "SpecialTileFreq";

i32 zoomImp = eZoom100;
bool bGridImp = false;
bool bPassabilityImp = false;
bool bAnimationImp = false;
bool bCyclingImp = false;
u32 autosaveMinutesImp = 0;
u32 specialTileFrequencyImp = SOptions::kDefaultSpecialTileFrequency;

// A saved number, or the given one when none is saved.
u32 readNumber(platform::Settings settings, const char* name, u32 number)
{
    u32 size = sizeof(number);
    platform::readSetting(settings, name, &number, &size);
    return number;
}

void writeNumber(platform::Settings settings, const char* name, u32 number)
{
    platform::writeNumber(settings, name, &number);
}
}

namespace SOptions {
const i32& kZoom = zoomImp;
const bool& kGrid = bGridImp;
const bool& kPassability = bPassabilityImp;
const bool& kAnimation = bAnimationImp;
const bool& kCycling = bCyclingImp;
const u32& kAutosaveMinutes = autosaveMinutesImp;
const u32& kSpecialTileFrequency = specialTileFrequencyImp;

void load()
{
    platform::Settings settings;
    if (!platform::openSettingsToRead(kKey, &settings))
        return;
    zoomImp = readNumber(settings, kZoomEntry, zoomImp);
    if (zoomImp < 0 || zoomImp >= kNumZooms)
        zoomImp = eZoom100;
    bGridImp = readNumber(settings, kGridEntry, bGridImp) != 0;
    bPassabilityImp = readNumber(settings, kPassabilityEntry, bPassabilityImp) != 0;
    bAnimationImp = readNumber(settings, kAnimationEntry, bAnimationImp) != 0;
    bCyclingImp = readNumber(settings, kCyclingEntry, bCyclingImp) != 0;
    autosaveMinutesImp = readNumber(settings, kAutosaveEntry, autosaveMinutesImp);
    if (autosaveMinutesImp > kMaxAutosaveMinutes)
        autosaveMinutesImp = 0;
    specialTileFrequencyImp = readNumber(settings, kSpecialTileFrequencyEntry, specialTileFrequencyImp);
    if (specialTileFrequencyImp > TTerrainPlacementOp::s_kMaxSpecialTileFrequency)
        specialTileFrequencyImp = kDefaultSpecialTileFrequency;
    platform::closeSettings(settings);
}

void setZoom(i32 zoom)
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

void setAutosaveMinutes(u32 minutes)
{
    autosaveMinutesImp = minutes;
}

void setSpecialTileFrequency(u32 frequency)
{
    specialTileFrequencyImp = frequency;
}

void save()
{
    platform::Settings settings;
    platform::createSettings(kKey, &settings);
    writeNumber(settings, kZoomEntry, kZoom);
    writeNumber(settings, kGridEntry, kGrid);
    writeNumber(settings, kPassabilityEntry, kPassability);
    writeNumber(settings, kAnimationEntry, kAnimation);
    writeNumber(settings, kCyclingEntry, kCycling);
    writeNumber(settings, kAutosaveEntry, kAutosaveMinutes);
    writeNumber(settings, kSpecialTileFrequencyEntry, kSpecialTileFrequency);
    platform::closeSettings(settings);
}
}
