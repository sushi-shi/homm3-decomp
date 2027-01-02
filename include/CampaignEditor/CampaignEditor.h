// The campaign editor application: its start, and the commands that open
// campaigns. New campaigns start in the game's Maps folder, and opening a
// campaign moves the document to the campaign's folder.
#ifndef HOMM3_CAMPAIGN_EDITOR_CAMPAIGNEDITOR_H
#define HOMM3_CAMPAIGN_EDITOR_CAMPAIGNEDITOR_H

#include "Platform/Utf8.h"

#include "fixed_ints.h"
#include "CampaignEditor/CampaignDoc.h"
#include "CampaignEditor/MainFrame.h"
#include "Editor/RecentFiles.h"
#include "Dialogs/MainWindow.h"
#include "EditorResources/EditorPictures.h"

// The resource manager over the game's Data directory, open for the
// application's lifetime, and the editor's texts.
class TResourceManagerSession {
public:
    TResourceManagerSession();
    ~TResourceManagerSession();
};

// What the dialogs list: the maps, movies and music of campaigns, players,
// artifacts, creatures, spells, skills, heroes, towns and resources.
void InitializeTraitsTables();

// The pictures of the original's program. Where the player does not have
// it they are empty, and a line in the log says why.
struct TEditorPictures {
    TEditorPictures();

    dialogs::Image m_toolBar;
    dialogs::Image m_splash;
    editorresources::Icon m_icon;
};

class TCampaignEditorApp : public dialogs::CommandTarget, private TMainFrame::TClient {
public:
    explicit TCampaignEditorApp(const TEditorPictures& pictures);

    TCampaignDoc& getDocument() { return _m_document; }
    TMainFrame& getMainFrame() { return _m_mainFrame; }

    // Opens a campaign by its game path (Platform/File.h). False if the player
    // keeps the one that is open.
    bool OpenDocumentFile(const utf8::Text& pathName) override;
    void Run() { _m_mainFrame.run(); }

protected:
    void OnAppAbout();
    void OnFileNew();
    void OnFileOpen();
    void OnOpenRecentFile(i32 id);
    void OnUpdateRecentFileMenu(i32 id, dialogs::CommandState& state);

private:
    void _newDocument();

    editorresources::Icon _m_icon;
    TRecentFiles _m_recentFiles;
    TCampaignDoc _m_document;
    TMainFrame _m_mainFrame;
};

#endif
