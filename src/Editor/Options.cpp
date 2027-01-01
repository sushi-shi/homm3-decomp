#include "Editor/common.h"
#include "terrain.h"

#include "Editor/EditorSettings.h"
#include "Editor/Options.h"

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
    const auto& settings = mapEditorSettings();
    zoomImp = settings.zoom.get();
    bGridImp = settings.grid.get();
    bPassabilityImp = settings.passability.get();
    bAnimationImp = settings.animation.get();
    bCyclingImp = settings.cycling.get();
    autosaveMinutesImp = settings.autosaveMinutes.get();
    specialTileFrequencyImp = settings.specialTileFrequency.get();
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
    auto& settings = mapEditorSettings();
    settings.zoom.set(kZoom);
    settings.grid.set(kGrid);
    settings.passability.set(kPassability);
    settings.animation.set(kAnimation);
    settings.cycling.set(kCycling);
    settings.autosaveMinutes.set(static_cast<i32>(kAutosaveMinutes));
    settings.specialTileFrequency.set(static_cast<i32>(kSpecialTileFrequency));
    settings.save();
}
}
