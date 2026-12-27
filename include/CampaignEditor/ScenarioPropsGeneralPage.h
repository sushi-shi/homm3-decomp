// The general page of the scenario properties sheet: the region, its color
// and text, the scenario's map file (imported, refreshed, exported or
// removed through the sheet), its difficulty and its prerequisites.
#ifndef HOMM3_CAMPAIGN_EDITOR_SCENARIOPROPSGENERALPAGE_H
#define HOMM3_CAMPAIGN_EDITOR_SCENARIOPROPSGENERALPAGE_H

#include <memory>

#include "fixed_ints.h"
#include "CampaignEditor/Campaign.h"
#include "CampaignEditor/resource.h"
#include "Dialogs/Dialog.h"

class TCampaignDoc;

class TScenarioPropsGeneralPage : public dialogs::Page {
public:
    // What the page asks of its sheet when the scenario's map changes.
    class TParentSheet {
    public:
        virtual void setMap(std::auto_ptr<TCampaignScenarioMap> pMap) = 0;
        virtual void removeMap() = 0;
    };

    TScenarioPropsGeneralPage(TParentSheet* pSheet, TCampaignDoc* pDoc, TCampaign* pCampaign, i32 scenario);

    bool wasModified() const { return _m_bModified; }

    enum { IDD = IDD_SCENARIO_PROPS_GENERAL };
    dialogs::Combo& _m_regionColorCombo = get<dialogs::Combo>(IDC_REGION_COLOR_COMBO);
    dialogs::Combo& _m_difficultyCombo = get<dialogs::Combo>(IDC_DIFFICULTY_COMBO);
    dialogs::Edit& _m_regionTextEdit = get<dialogs::Edit>(IDC_MESSAGE_EDIT);
    dialogs::Button& _m_exportButton = get<dialogs::Button>(IDC_EXPORT_BUTTON);
    dialogs::Button& _m_refreshButton = get<dialogs::Button>(IDC_REFRESH_BUTTON);
    dialogs::Button& _m_importButton = get<dialogs::Button>(IDC_IMPORT_BUTTON);
    dialogs::Button& _m_removeButton = get<dialogs::Button>(IDC_REMOVE_BUTTON);
    dialogs::Text& _m_mapFileStatic = get<dialogs::Text>(IDC_MAP_FILE_STATIC);
    dialogs::Text& _m_scenarioNameStatic = get<dialogs::Text>(IDC_SCENARIO_NAME_VALUE_STATIC);
    dialogs::Text& _m_regionNameStatic = get<dialogs::Text>(IDC_REGION_NAME_VALUE_STATIC);

    void onInit() override;
    void onOK() override;

protected:
    void OnImportButton();
    void OnExportButton();
    void OnRemoveButton();
    void OnRefreshButton();
    void OnCheckChangePrerequisiteList();

private:
    // The edited scenario, as every handler of the page reads and changes it.
    i32 _getScenarioIndex() const { return _m_scenario; }
    const TScenario& _getScenario() const { return _m_pCampaign->getScenario(_getScenarioIndex()); }
    void _fillPrerequisiteList();
    void _checkPrerequisites();

    TParentSheet* _m_pSheet;
    TCampaignDoc* _m_pDoc;
    TCampaign* _m_pCampaign;
    i32 _m_scenario;
    bool _m_bModified;
    bool _m_bMapChanged;
    dialogs::CheckList& _m_prerequisiteList = get<dialogs::CheckList>(IDC_PREREQUISITE_LIST);
};

#endif
