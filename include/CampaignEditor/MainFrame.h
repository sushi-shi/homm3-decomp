// The campaign editor's main frame: a tool bar and a two-pane status bar
// around the campaign map, whose second pane shows the selected region's
// name for the view. Menu texts, command prompts and tool tips come from the
// editor's text files.
#ifndef HOMM3_CAMPAIGN_EDITOR_MAINFRAME_H
#define HOMM3_CAMPAIGN_EDITOR_MAINFRAME_H

#include <map>
#include "Platform/Utf8.h"
#include <utility>

#include "CampaignEditor/CampaignView.h"
#include "Dialogs/MainWindow.h"

class TCampaignDoc;

class TMainFrame : public dialogs::MainWindow, private TCampaignView::TStatusUI {
public:
    // The application, which opens a campaign dropped on the window.
    class TClient {
    public:
        virtual bool OpenDocumentFile(const utf8::Text& pathName) = 0;
    };

    // The tool bar has the pictures, or words if there are none.
    TMainFrame(TClient* pClient, TCampaignDoc* pDocument, const dialogs::Image& toolBarPictures);

    TCampaignView& getView() { return _m_view; }
    // The document's name and the editor's.
    utf8::Text title() const override;
    utf8::Text prompt(i32 id) const override;
    utf8::Text tip(i32 id) const override;
    bool onClose() override;
    void onFileDropped(const utf8::Text& path) override;
    bool hasChanges() const override;

protected:
    void OnAppExit();

private:
    void setScenarioName(const utf8::Text& name) override;

    TClient* _m_pClient;
    TCampaignDoc* _m_pDocument;
    TCampaignView _m_view;
    // The prompt and the tool tip of each command.
    std::map<i32, std::pair<utf8::Text, utf8::Text>> _m_commandTexts;
};

#endif
