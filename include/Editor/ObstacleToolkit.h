// The obstacle toolkit: the obstacle tool bar above the brush label and
// its tool bar. It keeps the label, the minimum size it lays itself out to
// and the two tool bars, owned by auto_ptrs.
//
// Evidence: ObstacleToolkit.cpp; GOG only, file name inferred from the
// RTTI name. The constructor gives the layout (0xb0 bytes), the label at
// +0x5c.
#ifndef HOMM3_EDITOR_OBSTACLETOOLKIT_H
#define HOMM3_EDITOR_OBSTACLETOOLKIT_H

#include <memory>

#include "Editor/ToolkitBase.h"

class TObstacleToolkit : public TToolkitBase {
public:
    TObstacleToolkit(CWnd* pParent);

    CSize getMinSize() const { return _m_minSize; }

protected:
    virtual void DoDataExchange(CDataExchange* pDX);
    DECLARE_MESSAGE_MAP()

private:
    CStatic _m_brushStatic;
    CSize _m_minSize;
    std::auto_ptr<TToolkitBaseToolBar> _m_pToolBar;
    std::auto_ptr<TToolkitBaseToolBar> _m_pBrushToolBar;
};

#endif  /* HOMM3_EDITOR_OBSTACLETOOLKIT_H */
