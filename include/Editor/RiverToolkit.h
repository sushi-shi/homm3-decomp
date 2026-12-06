// RiverToolkit.h - the river toolkit: the river type tool bar under its label.
// The Windows toolkit is a modeless dialog page (0xa4 bytes).
#ifndef HOMM3_EDITOR_RIVERTOOLKIT_H
#define HOMM3_EDITOR_RIVERTOOLKIT_H

#include "Editor/ToolkitBase.h"

class TRiverToolkit : public TToolkitBase {
public:
    TRiverToolkit(CWnd* pParent);
    virtual ~TRiverToolkit();

    CSize getMinSize() const { return _m_minSize; }

protected:
    virtual void DoDataExchange(CDataExchange* pDX);
    DECLARE_MESSAGE_MAP()

private:
    CStatic _m_riverTypeStatic;
    CSize _m_minSize;
    TToolkitBaseToolBar* _m_pToolBar;
};

#endif
