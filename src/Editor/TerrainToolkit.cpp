#include "Editor/TerrainToolkit.h"

#include "Editor/MapEditorText.h"
#include "Editor/resource.h"

TTerrainToolkit::TTerrainToolkit() : TToolkitBase(IDD_TERRAIN_TOOLKIT)
{
    _addLabel(IDC_TOOLKIT_STATIC, kBrushStr);
    _addToolBar(IDR_BRUSH_TOOLBAR);
    _addLabel(IDC_TERRAIN_TYPE_STATIC, kTerrainTypeStr);
    _addToolBar(IDR_TERRAIN_TOOLBAR);
}
