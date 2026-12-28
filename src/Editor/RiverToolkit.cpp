#include "Editor/RiverToolkit.h"

#include "Editor/MapEditorText.h"
#include "Editor/resource.h"

TRiverToolkit::TRiverToolkit() : TToolkitBase(IDD_RIVER_TOOLKIT)
{
    _addLabel(IDC_RIVER_TYPE_STATIC, kRiverTypeStr);
    _addToolBar(IDR_RIVER_TOOLBAR);
}
