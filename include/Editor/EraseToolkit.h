// The erase toolkit: the brush tool bar under its label. It keeps the
// label, the minimum size it lays itself out to and the tool bar.
#ifndef HOMM3_EDITOR_ERASETOOLKIT_H
#define HOMM3_EDITOR_ERASETOOLKIT_H

#include "Editor/ToolkitBase.h"

class TEraseToolkit : public TToolkitBase {
public:
    TEraseToolkit(CWnd* pParent);
    virtual ~TEraseToolkit();

    CSize getMinSize() const { return _m_minSize; }

protected:
    virtual void DoDataExchange(CDataExchange* pDX);
    DECLARE_MESSAGE_MAP()

private:
    CStatic _m_brushStatic;
    CSize _m_minSize;
    TToolkitBaseToolBar* _m_pToolBar;
};

#endif
