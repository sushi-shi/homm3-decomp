// RoadToolkit.h - the road toolkit: the road type tool bar under its label.
// The Windows toolkit is a modeless dialog page (0xa4 bytes).
#ifndef HOMM3_EDITOR_ROADTOOLKIT_H
#define HOMM3_EDITOR_ROADTOOLKIT_H

#include "Editor/ToolkitBase.h"

class TRoadToolkit : public TToolkitBase {
public:
    TRoadToolkit(CWnd* pParent);
    virtual ~TRoadToolkit();

    CSize getMinSize() const { return _m_minSize; }

protected:
    virtual void DoDataExchange(CDataExchange* pDX);
    DECLARE_MESSAGE_MAP()

private:
    CStatic _m_roadTypeStatic;
    CSize _m_minSize;
    TToolkitBaseToolBar* _m_pToolBar;
};

#endif
