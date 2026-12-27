// The editor's main window: the menu, the tool bar, the mode bar, the map view
// and a four-pane status bar. It is the map view's status bar interface, keeps
// which bars it shows with the editor's settings, and gives every command its
// status bar prompt and tool tip from "editrcmd.txt".
#ifndef HOMM3_EDITOR_MAINFRAME_H
#define HOMM3_EDITOR_MAINFRAME_H

#include <memory>
#include <string>
#include <vector>

#include "fixed_ints.h"
#include "Dialogs/MainWindow.h"
#include "Dialogs/WindowPainter.h"
#include "Editor/MapView.h"

class TMapEditorApp;

class TMainFrame : public dialogs::MainWindow, private TMapView::TStatusUI {
public:
    explicit TMainFrame(TMapEditorApp* pApp);
    ~TMainFrame() override;

    // The window as the player last had it.
    static dialogs::WindowSize loadWindowSize();
    static void saveWindowSize(const dialogs::WindowSize& size);

    // The document must have a map.
    void createView(TMapDoc* pDocument);
    TMapView* getPView() { return _m_pView.get(); }
    void showRecentFiles(const std::vector<std::string>& pathNames);
    void showDocumentName(const std::string& name);

    std::string prompt(i32 command) const override;
    std::string tip(i32 command) const override;
    bool onClose() override;
    i32 onIdle() override;
    void onDropFile(const std::string& name) override;

private:
    void showObjectName() override;
    void hideObjectName() override;
    void setObjectName(const std::string& name) override;
    void setCurPlayer(TPlayer player) override;
    void setMapSize(u32 width, u32 height, bool bTwoLayer) override;

    void OnViewToolBar();
    void OnUpdateViewToolBar(dialogs::CommandState& state);
    void OnViewModeBar();
    void OnUpdateViewModeBar(dialogs::CommandState& state);
    void OnViewStatusBar();
    void OnUpdateViewStatusBar(dialogs::CommandState& state);

    void _loadLayout();
    void _saveLayout();

    TMapEditorApp* _m_pApp;
    dialogs::Toolbar& _m_toolBar;
    dialogs::Toolbar& _m_modeBar;
    std::unique_ptr<TMapView> _m_pView;
};

#endif
