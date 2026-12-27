// The map editor application: the document, the main window, the recent files,
// the clocks of the animations, and the commands of the File, View and Tools
// menus that are not the map view's.
#ifndef HOMM3_EDITOR_MAPEDITOR_H
#define HOMM3_EDITOR_MAPEDITOR_H

#include <string>

#include "fixed_ints.h"
#include "Dialogs/MainWindow.h"
#include "Editor/MainFrame.h"
#include "Editor/MapDoc.h"
#include "Editor/RecentFiles.h"

class TMapEditorApp : public dialogs::CommandTarget {
public:
    // The desktop must be there, and the editor's data loaded (loadData).
    TMapEditorApp();
    ~TMapEditorApp() override;

    // Once for the program: open the archives with the texts and the program's
    // pictures, then load the tables and read the options.
    static void openData();
    static void loadData();

    // Open a map, or make a new one if there is no path or it cannot be opened,
    // and show the main window's view of it.
    void InitInstance(const std::string& pathName);
    // Show the main window until it is closed.
    void Run() { _m_mainFrame.run(); }

    TMapDoc& getDocument() { return _m_document; }
    TMainFrame& getMainFrame() { return _m_mainFrame; }

    // The main window's: whether it may close, the time between two pictures,
    // and a file that was dropped on it.
    bool OnClose();
    i32 OnIdle();
    void OnFileDropped(const std::string& name);

private:
    void OnAppAbout();
    void OnAppExit();
    void OnFileNew();
    void OnFileOpen();
    void OnFileSave();
    void OnFileSaveAs();
    void OnFileExportText();
    void OnFileImportText();
    void OnFileRecent(i32 id);
    void OnUpdateFileRecent(i32 id, dialogs::CommandState& state);
    void OnToolsRepaintMap();
    void OnToolsOptions();
    void OnViewObjectAnimation();
    void OnUpdateViewObjectAnimation(dialogs::CommandState& state);
    void OnViewTerrainAnimation();
    void OnUpdateViewTerrainAnimation(dialogs::CommandState& state);
    void OnViewGrid();
    void OnUpdateViewGrid(dialogs::CommandState& state);
    void OnViewPassability();
    void OnUpdateViewPassability(dialogs::CommandState& state);
    void OnViewZoomIn();
    void OnUpdateViewZoomIn(dialogs::CommandState& state);
    void OnViewZoomOut();
    void OnUpdateViewZoomOut(dialogs::CommandState& state);

    void _openDocument(const std::string& pathName);
    void _loadDocument(const std::string& pathName);
    void _onDocumentNamed();
    void _setZoom(i32 zoom);
    void _autosave(u32 time);

    TMapDoc _m_document;
    bool _m_bOwnsAutosave;
    u32 _m_ownsAutosaveTime;
    TRecentFiles _m_recentFiles;
    u32 _m_animationTime;
    TMainFrame _m_mainFrame;
};

#endif
