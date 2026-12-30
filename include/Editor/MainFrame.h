// The editor's main window: an AppWizard MFC frame with the tool bar, the
// mode bar and a four-pane status bar. It is the map view's status bar
// interface, keeps the frame's placement and the bars' layout in the
// registry, and gives every command its status bar prompt and tool tip
// from "editrcmd.txt". It holds the three bars, the object name pane's
// width and whether the frame is yet to be activated.
#ifndef HOMM3_EDITOR_MAINFRAME_H
#define HOMM3_EDITOR_MAINFRAME_H

#include "fixed_ints.h"
#include "Editor/stdafx.h"
#include "Editor/common.h"

#include "Editor/MapView.h"

class TMainFrame : public CFrameWnd, private TMapView::TStatusUI {
    DECLARE_DYNCREATE(TMainFrame)

protected:
    TMainFrame();

public:
    virtual ~TMainFrame();
    virtual BOOL DestroyWindow();
    virtual BOOL PreCreateWindow(CREATESTRUCT& cs);
    virtual void GetMessageString(UINT nID, CString& rMessage) const;
    virtual void ActivateFrame(i32 nCmdShow = -1);

protected:
    virtual BOOL OnCreateClient(LPCREATESTRUCT lpcs, CCreateContext* pContext);

    afx_msg int OnCreate(LPCREATESTRUCT lpCreateStruct);
    afx_msg void OnGetMinMaxInfo(MINMAXINFO* lpMMI);
    afx_msg LRESULT OnCommandHelp(WPARAM wParam, LPARAM lParam);
    afx_msg LRESULT OnDisplayChange(WPARAM wParam, LPARAM lParam);
    afx_msg void OnSysCommand(UINT nID, LPARAM lParam);
    afx_msg BOOL OnQueryOpen();
    afx_msg BOOL OnToolTipText(UINT id, NMHDR* pNMHDR, LRESULT* pResult);
    DECLARE_MESSAGE_MAP()

private:
    virtual void showObjectName();
    virtual void hideObjectName();
    virtual void setObjectName(const char* name);
    virtual void setCurPlayer(TPlayer player);
    virtual void setMapSize(u32 width, u32 height, bool bTwoLayer);

    CStatusBar _m_statusBar;
    CToolBar _m_toolBar;
    CToolBar _m_modeBar;
    i32 _m_objectNamePaneWidth;
    bool _m_bFirstActivation;
};

#endif
