#include "Editor/ObstacleToolkit.h"

#include "Editor/MapEditorText.h"
#include "Editor/resource.h"

TObstacleToolkit::TObstacleToolkit() : TToolkitBase(IDD_OBSTACLE_TOOLKIT)
{
    _addToolBar(IDR_OBSTACLE_TOOLBAR);
    _addLabel(IDC_TOOLKIT_STATIC, kBrushStr);
    _addToolBar(IDR_OBSTACLE_BRUSH_TOOLBAR);
}
