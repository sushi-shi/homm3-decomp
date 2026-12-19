// The road toolkit: the road type tool bar under its label. It keeps the
// label, the minimum size it lays itself out to and the tool bar.
//
// Evidence: RoadToolkit.cpp; Loki h3maped object 65. A modeless dialog
// page of 0xa4 bytes, the label at +0x5c.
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

#endif  /* HOMM3_EDITOR_ROADTOOLKIT_H */
