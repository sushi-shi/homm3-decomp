// The campaign document: the campaign being edited, the campaign version
// that decides the file version it is written with, the file it came from,
// and what File New asked for. It carries out the commands of the File menu
// that concern the open campaign.
#ifndef HOMM3_CAMPAIGN_EDITOR_CAMPAIGNDOC_H
#define HOMM3_CAMPAIGN_EDITOR_CAMPAIGNDOC_H

#include <memory>
#include <optional>
#include <string>

#include "fixed_ints.h"
#include "CampaignEditor/Campaign.h"
#include "Dialogs/FileDialog.h"
#include "Dialogs/MainWindow.h"

class TCampaignView;
class TFileFailure;
class TRecentFiles;

class TCampaignDoc : public dialogs::CommandTarget {
public:
    explicit TCampaignDoc(TRecentFiles* pRecentFiles);

    TCampaign* getCampaign() const { return _m_pCampaign.get(); }
    i32 getVersion() const { return _m_version; }
    void setVersion(i32 newVersion);
    // File New on an open document: SaveModified asks for the new
    // campaign's map.
    void setBNewCampaign(bool bNewCampaign) { _m_bNewCampaign = bNewCampaign; }

    bool IsModified() const { return _m_bModified; }
    void SetModifiedFlag(bool bModified = true) { _m_bModified = bModified; }
    // The view that shows the document, none in a test of the dialogs.
    void setView(TCampaignView* pView) { _m_pView = pView; }
    void UpdateAllViews();

    // The game path (Platform/File.h) of the campaign's file, "" for a new
    // campaign, and its name for the title of the window.
    const std::string& GetPathName() const { return _m_pathName; }
    void SetPathName(const std::string& pathName);
    std::string GetTitle() const;

    void OnNewDocument();
    // They report a failure themselves and return false.
    bool OnOpenDocument(const std::string& pathName);
    bool OnSaveDocument(const std::string& pathName);
    // Asks whether to save the campaign before it goes. False if it stays.
    bool SaveModified();

    // The folder that files are asked for in, and that the scenarios' maps are
    // refreshed from: the game's Maps, or that of the last campaign the player
    // chose. New files, also the exported maps, go to the player's own Maps.
    void setFolderOf(const std::string& pathName);
    std::string getFolderToSave() const;
    std::optional<std::string> promptFileName(dialogs::FileQuestion::Purpose purpose, const dialogs::FileFilter& filter,
                                              const std::string& name) const;
    // The same for a campaign.
    std::optional<std::string> promptCampaignFileName(dialogs::FileQuestion::Purpose purpose, const std::string& name) const;

    std::auto_ptr<TCampaignScenarioMap> loadScenarioMap(const std::string& pathName);
    void exportScenarioMap(const TCampaignScenarioMap* pMap, const std::string& pathName);

protected:
    void OnFileSave();
    void OnFileSaveAs();
    void OnRefreshScenarioMaps();
    void OnExportScenarioMaps();
    void OnExportText();
    void OnImportText();

private:
    bool _save();
    bool _saveAs();
    std::optional<std::string> _promptTextFileName(dialogs::FileQuestion::Purpose purpose) const;
    bool _load(const std::string& pathName);

    TRecentFiles* _m_pRecentFiles;
    TCampaignView* _m_pView;
    std::unique_ptr<TCampaign> _m_pCampaign;
    i32 _m_version;
    bool _m_bModified;
    std::string _m_pathName;
    // A game path with a separator at its end.
    std::string _m_folder;
    bool _m_bNewCampaign;
    // What File New asked for: the campaign version and type the next new
    // document gets.
    struct TNewCampaignOptions {
        TNewCampaignOptions(i32 version, i32 type) : m_version(version), m_type(type) {}

        i32 m_version;
        i32 m_type;
    };
    TNewCampaignOptions _m_newOptions;
    // Whether the campaign or one of its maps told the code page of the texts.
    bool _m_bCodePageKnown;
};

#endif
