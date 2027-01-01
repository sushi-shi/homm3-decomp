// An out-of-range zoom resets to full size. An autosave period over an
// hour turns autosave off, and a special tile frequency over 8 returns to its default 4.
#include "Editor/common.h"
#include "terrain.h"

#include "Platform/Settings.h"
#include "Editor/Options.h"
#include "Editor/Tile.h"
#include "terrainplacement.h"

namespace {
i32 zoomImp = eZoom100;
bool bGridImp = false;
bool bPassabilityImp = false;
bool bAnimationImp = false;
bool bCyclingImp = false;
u32 autosaveMinutesImp = 0;
u32 specialTileFrequencyImp = SOptions::kDefaultSpecialTileFrequency;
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
    const auto& settings = platform::mapEditorSettings();
    zoomImp = settings.number("view", "zoom").value_or(zoomImp);
    if (zoomImp < 0 || zoomImp >= kNumZooms)
        zoomImp = eZoom100;
    bGridImp = settings.flag("view", "grid", bGridImp);
    bPassabilityImp = settings.flag("view", "passability", bPassabilityImp);
    bAnimationImp = settings.flag("view", "animation", bAnimationImp);
    bCyclingImp = settings.flag("view", "cycling", bCyclingImp);
    autosaveMinutesImp = settings.number("editing", "autosave_minutes").value_or(autosaveMinutesImp);
    if (autosaveMinutesImp > kMaxAutosaveMinutes)
        autosaveMinutesImp = 0;
    specialTileFrequencyImp = settings.number("editing", "special_tile_frequency").value_or(specialTileFrequencyImp);
    if (specialTileFrequencyImp > TTerrainPlacementOp::s_kMaxSpecialTileFrequency)
        specialTileFrequencyImp = kDefaultSpecialTileFrequency;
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
    auto& settings = platform::mapEditorSettings();
    settings.setNumber("view", "zoom", kZoom);
    settings.setFlag("view", "grid", kGrid);
    settings.setFlag("view", "passability", kPassability);
    settings.setFlag("view", "animation", kAnimation);
    settings.setFlag("view", "cycling", kCycling);
    settings.setNumber("editing", "autosave_minutes", kAutosaveMinutes);
    settings.setNumber("editing", "special_tile_frequency", kSpecialTileFrequency);
    settings.save();
}
}
