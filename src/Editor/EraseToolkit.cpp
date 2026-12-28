#include "Editor/EraseToolkit.h"

#include "Editor/MapEditorText.h"
#include "Editor/resource.h"

TEraseToolkit::TEraseToolkit() : TToolkitBase(IDD_ERASE_TOOLKIT)
{
    _addLabel(IDC_TOOLKIT_STATIC, kBrushStr);
    _addToolBar(IDR_BRUSH_TOOLBAR);
}
