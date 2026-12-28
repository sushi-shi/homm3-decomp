#include "Editor/RoadToolkit.h"

#include "Editor/MapEditorText.h"
#include "Editor/resource.h"

TRoadToolkit::TRoadToolkit() : TToolkitBase(IDD_ROAD_TOOLKIT)
{
    _addLabel(IDC_ROAD_TYPE_STATIC, kRoadTypeStr);
    _addToolBar(IDR_ROAD_TOOLBAR);
}
