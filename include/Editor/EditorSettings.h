#ifndef HOMM3_EDITOR_SETTINGS_H
#define HOMM3_EDITOR_SETTINGS_H

#include "Editor/Options.h"
#include "Editor/Tile.h"
#include "Editor/terrainplacement.h"
#include "Platform/Settings.h"

struct EditorSettings : platform::Settings {
    using Settings::Settings;
    Strings recentFiles = field("files", "recent", std::vector<std::string>{});
};

struct CampaignEditorSettings final : EditorSettings {
    using EditorSettings::EditorSettings;
};

struct MapEditorSettings final : EditorSettings {
    using EditorSettings::EditorSettings;

    Number zoom = range<eZoom100, kNumZooms - 1, eZoom100>("view", "zoom");
    Flag grid = field("view", "grid", false);
    Flag passability = field("view", "passability", false);
    Flag animation = field("view", "animation", false);
    Flag cycling = field("view", "cycling", false);
    Flag toolbar = field("view", "toolbar", true);
    Flag modeBar = field("view", "mode_bar", true);
    Flag statusBar = field("view", "status_bar", true);

    Number autosaveMinutes = range<0, SOptions::kMaxAutosaveMinutes, 0>("editing", "autosave_minutes");
    Number specialTileFrequency = range<0, TTerrainPlacementOp::s_kMaxSpecialTileFrequency,
                                         SOptions::kDefaultSpecialTileFrequency>("editing", "special_tile_frequency");

    Number width = field("window", "width", 1200);
    Number height = field("window", "height", 900);
    Flag maximized = field("window", "maximized", false);
    OptionalNumber left = optionalNumber("window", "left", 0);
    OptionalNumber top = optionalNumber("window", "top", 0);
};

inline MapEditorSettings& mapEditorSettings()
{
    static MapEditorSettings settings("map-editor.toml");
    return settings;
}

inline CampaignEditorSettings& campaignEditorSettings()
{
    static CampaignEditorSettings settings("campaign-editor.toml");
    return settings;
}

#endif
