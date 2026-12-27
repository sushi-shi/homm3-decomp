// The general page of the scenario properties sheet. A scenario without a
// map offers only its region color and the import button. Prerequisites are
// the other scenarios with maps that do not already require this one; an
// indirect prerequisite shows checked and disabled.
#include "CampaignEditor/common.h"

#include "campaignmap.h"
#include "Editor/Player.h"
#include "CampaignEditor/Campaign.h"
#include "CampaignEditor/CampaignDoc.h"
#include "CampaignEditor/CampaignEditorText.h"
#include "CampaignEditor/DialogUtil.h"
#include "CampaignEditor/ScenarioPropsGeneralPage.h"
#include "Dialogs/Layout.h"

TScenarioPropsGeneralPage::TScenarioPropsGeneralPage(TParentSheet* pSheet, TCampaignDoc* pDoc,
                                                     TCampaign* pCampaign, i32 scenario)
    : Page(TScenarioPropsGeneralPage::IDD),
      _m_pSheet(pSheet),
      _m_pDoc(pDoc),
      _m_pCampaign(pCampaign),
      _m_scenario(scenario),
      _m_bModified(false),
      _m_bMapChanged(false)
{
    setText(SScenarioPropsGeneralPageText::kCaptionStr);
    onClick(IDC_IMPORT_BUTTON, &TScenarioPropsGeneralPage::OnImportButton);
    onClick(IDC_EXPORT_BUTTON, &TScenarioPropsGeneralPage::OnExportButton);
    onClick(IDC_REMOVE_BUTTON, &TScenarioPropsGeneralPage::OnRemoveButton);
    onClick(IDC_REFRESH_BUTTON, &TScenarioPropsGeneralPage::OnRefreshButton);
    onCheck(IDC_PREREQUISITE_LIST, &TScenarioPropsGeneralPage::OnCheckChangePrerequisiteList);
}

void TScenarioPropsGeneralPage::_fillPrerequisiteList()
{
    _m_prerequisiteList.clear();
    for (i32 scenario = 0; scenario < getNumRegions(_m_pCampaign->getMapTraits()); scenario++) {
        if (scenario == _m_scenario)
            continue;
        const TCampaignScenarioMap* pMap = _m_pCampaign->getScenario(scenario).getMap();
        if (pMap == NULL || _m_pCampaign->getBPrerequisite(scenario, _m_scenario))
            continue;
        const TCampaignMapTraits::TRegionTraits& region =
            _m_pCampaign->getMapTraits().m_akRegionTraits[scenario];
        i32 index = _m_prerequisiteList.add(pMap->m_name + " - " + region.m_name);
        _m_prerequisiteList.setItemData(index, scenario);
    }
}

void TScenarioPropsGeneralPage::_checkPrerequisites()
{
    i32 count = _m_prerequisiteList.count();
    for (i32 i = 0; i < count; i++) {
        i32 prerequisite = _m_prerequisiteList.itemData(i);
        if (_m_pCampaign->getBDirectPrerequisite(_m_scenario, prerequisite)) {
            _m_prerequisiteList.enableItem(i, true);
            _m_prerequisiteList.setCheck(i, 1);
        } else if (_m_pCampaign->getBPrerequisite(_m_scenario, prerequisite)) {
            _m_prerequisiteList.enableItem(i, false);
            _m_prerequisiteList.setCheck(i, 1);
        } else {
            _m_prerequisiteList.enableItem(i, true);
            _m_prerequisiteList.setCheck(i, 0);
        }
    }
}

void TScenarioPropsGeneralPage::onInit()
{
    control(IDC_REGION_NAME_STATIC).setText(SScenarioPropsGeneralPageText::kMapRegionNameStr);
    control(IDC_REGION_COLOR_STATIC).setText(SScenarioPropsGeneralPageText::kRegionFlagColorLabelStr);
    control(IDC_SCENARIO_NAME_STATIC).setText(SScenarioPropsGeneralPageText::kNameStaticStr);
    control(IDC_MAP_FILE_GROUP).setText(SScenarioPropsGeneralPageText::kMapFileStaticStr);
    control(IDC_IMPORT_BUTTON).setText(SScenarioPropsGeneralPageText::kImportMapFileButtonStr);
    control(IDC_REFRESH_BUTTON).setText(SScenarioPropsGeneralPageText::kRefreshMapFileButtonStr);
    control(IDC_EXPORT_BUTTON).setText(SScenarioPropsGeneralPageText::kExportMapFileButtonStr);
    control(IDC_REMOVE_BUTTON).setText(SScenarioPropsGeneralPageText::kRemoveMapFileButtonStr);
    control(IDC_DIFFICULTY_STATIC).setText(SScenarioPropsGeneralPageText::kDifficultyTextStr);
    control(IDC_PREREQUISITES_STATIC).setText(SScenarioPropsGeneralPageText::kPrereqsStaticStr);
    control(IDC_REGION_TEXT_STATIC).setText(SScenarioPropsGeneralPageText::kRegionTextStaticStr);
    _m_bModified = false;
    _m_bMapChanged = false;
    Page::onInit();
    for (u32 player = 0; player < kNumPlayers; player++)
        _m_regionColorCombo.setItemData(_m_regionColorCombo.add(akPlayerTraits[player].m_pColorName), player);
    _m_regionColorCombo.select(_m_regionColorCombo.itemWith(_getScenario().getRegionColor()));
    const char* const akDifficultyNames[TScenario::kNumDifficulties] = {
        kEasyDifficultyStr, kNormalDifficultyStr, kToughDifficultyStr, kExpertDifficultyStr, kImpossibleDifficultyStr
    };
    for (u32 difficulty = 0; difficulty < TScenario::kNumDifficulties; difficulty++)
        _m_difficultyCombo.setItemData(_m_difficultyCombo.add(akDifficultyNames[difficulty]), difficulty);
    _m_regionTextEdit.setLimit(TScenario::s_kMaxRegionDescLen);
    _m_regionNameStatic.setText(_m_pCampaign->getMapTraits().m_akRegionTraits[_m_scenario].m_name);
    if (_getScenario().getMap() != NULL) {
        const TCampaignScenarioMap* pMap = _getScenario().getMap();
        _m_scenarioNameStatic.setText(dialogs::captionShowing(pMap->m_name));
        _m_mapFileStatic.setText(dialogs::captionShowing(pMap->m_fileName));
        _m_importButton.show(false);
        _fillPrerequisiteList();
        _checkPrerequisites();
        _m_difficultyCombo.select(_m_difficultyCombo.itemWith(_getScenario().getDifficulty()));
        _m_regionTextEdit.setText(toEditText(_getScenario().getRegionDesc()));
    } else {
        _m_scenarioNameStatic.setText(kNoneStr);
        _m_mapFileStatic.setText(kNoneStr);
        _m_refreshButton.show(false);
        _m_exportButton.enable(false);
        _m_removeButton.enable(false);
        _m_prerequisiteList.enable(false);
        _m_difficultyCombo.enable(false);
        _m_regionTextEdit.enable(false);
    }
}

// Write the region color, difficulty and region text into the campaign
// being edited, and note whether anything now differs from the document's
// campaign. Map changes already went through the sheet.
void TScenarioPropsGeneralPage::onOK()
{
    Page::onOK();
    const TScenario& scenario = _getScenario();
    _m_pCampaign->modifyScenario(_m_scenario)
        .setRegionColor(_m_regionColorCombo.itemData(_m_regionColorCombo.selected()));
    if (scenario.getMap() != NULL) {
        _m_pCampaign->modifyScenario(_m_scenario)
            .setDifficulty(_m_difficultyCombo.selectedData(scenario.getDifficulty()));
        _m_pCampaign->modifyScenario(_getScenarioIndex()).setRegionDesc(fromEditText(_m_regionTextEdit.text()));
    }
    i32 scenarioIndex = _m_scenario;
    const TCampaign* pOldCampaign = _m_pDoc->getCampaign();
    const TScenario& oldScenario = pOldCampaign->getScenario(scenarioIndex);
    const TScenario& newScenario = _getScenario();
    _m_bModified = _m_bModified || _m_bMapChanged || newScenario.getRegionColor() != oldScenario.getRegionColor();
    if (!_m_bModified && scenario.getMap() != NULL) {
        if (newScenario.getDifficulty() != oldScenario.getDifficulty()
            || newScenario.getRegionDesc() != oldScenario.getRegionDesc()) {
            _m_bModified = true;
        } else {
            for (i32 prerequisite = 0; prerequisite < _m_pCampaign->getMapTraits().m_numRegions;
                 prerequisite++) {
                if (prerequisite != _m_scenario
                    && pOldCampaign->getBDirectPrerequisite(_m_scenario, prerequisite)
                           != _m_pCampaign->getBDirectPrerequisite(_m_scenario, prerequisite)) {
                    _m_bModified = true;
                    break;
                }
            }
        }
    }
}

void TScenarioPropsGeneralPage::OnImportButton()
{
    std::optional<std::string> pathName = _m_pDoc->promptFileName(dialogs::FileQuestion::Purpose::Open,
                                                                  dialogs::filterOf(kMapFileFilterStr), "");
    if (pathName) {
        std::auto_ptr<TCampaignScenarioMap> pMap = _m_pDoc->loadScenarioMap(*pathName);
        if (pMap.get() != NULL) {
            _m_bMapChanged = true;
            _m_pSheet->setMap(pMap);
            const TCampaignScenarioMap* pNewMap = _getScenario().getMap();
            _m_scenarioNameStatic.setText(dialogs::captionShowing(pNewMap->m_name));
            _m_mapFileStatic.setText(dialogs::captionShowing(pNewMap->m_fileName));
            _m_importButton.show(false);
            _m_refreshButton.show();
            _m_exportButton.enable();
            _m_removeButton.enable();
            _m_prerequisiteList.enable();
            _fillPrerequisiteList();
            _checkPrerequisites();
            _m_difficultyCombo.enable();
            _m_difficultyCombo.select(_m_difficultyCombo.itemWith(TScenario::eDifficultyNormal));
            _m_regionTextEdit.enable();
        }
    }
}

void TScenarioPropsGeneralPage::OnRefreshButton()
{
    const TCampaignScenarioMap* pMap = _getScenario().getMap();
    std::optional<std::string> pathName = _m_pDoc->promptFileName(dialogs::FileQuestion::Purpose::Open,
                                                                  dialogs::filterOf(kMapFileFilterStr),
                                                                  dialogs::pathOfText(pMap->m_fileName));
    if (pathName) {
        std::auto_ptr<TCampaignScenarioMap> pNewMap = _m_pDoc->loadScenarioMap(*pathName);
        if (pNewMap.get() != NULL) {
            _m_bMapChanged = true;
            _m_pSheet->setMap(pNewMap);
            pMap = _getScenario().getMap();
            _m_scenarioNameStatic.setText(dialogs::captionShowing(pMap->m_name));
            _m_mapFileStatic.setText(dialogs::captionShowing(pMap->m_fileName));
        }
    }
}

void TScenarioPropsGeneralPage::OnExportButton()
{
    const TCampaignScenarioMap* pMap = _getScenario().getMap();
    std::optional<std::string> pathName = _m_pDoc->promptFileName(dialogs::FileQuestion::Purpose::Save,
                                                                  dialogs::filterOf(kMapFileFilterStr),
                                                                  dialogs::pathOfText(pMap->m_fileName));
    if (pathName)
        _m_pDoc->exportScenarioMap(pMap, *pathName);
}

void TScenarioPropsGeneralPage::OnRemoveButton()
{
    _m_bMapChanged = true;
    _m_pSheet->removeMap();
    _m_scenarioNameStatic.setText(kNoneStr);
    _m_mapFileStatic.setText(kNoneStr);
    _m_refreshButton.show(false);
    _m_importButton.show();
    _m_exportButton.enable(false);
    _m_removeButton.enable(false);
    _m_prerequisiteList.clear();
    _m_prerequisiteList.enable(false);
    _m_difficultyCombo.select(-1);
    _m_difficultyCombo.enable(false);
    _m_regionTextEdit.setText("");
    _m_regionTextEdit.enable(false);
}

void TScenarioPropsGeneralPage::OnCheckChangePrerequisiteList()
{
    i32 index = _m_prerequisiteList.selected();
    i32 prerequisite = _m_prerequisiteList.itemData(index);
    _m_pCampaign->setBPrerequisite(_m_scenario, prerequisite, _m_prerequisiteList.check(index) != 0);
    _checkPrerequisites();
}
