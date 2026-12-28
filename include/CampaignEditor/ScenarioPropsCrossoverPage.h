// The crossover page of the scenario properties sheet: what the heroes
// keep from the previous scenario, and check lists of the creatures and
// artifacts they keep.
#ifndef HOMM3_CAMPAIGN_EDITOR_SCENARIOPROPSCROSSOVERPAGE_H
#define HOMM3_CAMPAIGN_EDITOR_SCENARIOPROPSCROSSOVERPAGE_H

#include "fixed_ints.h"
#include "CampaignEditor/Campaign.h"
#include "CampaignEditor/resource.h"
#include "Dialogs/Dialog.h"

class TScenarioPropsCrossoverPage : public dialogs::Page {
public:
    TScenarioPropsCrossoverPage(const TScenario& oldScenario, TScenario& newScenario, i32 campaignVersion);

    bool wasModified() const { return _m_bModified; }
    // Shows the scenario's crossover again (its map may have changed).
    void update();

    enum { IDD = IDD_SCENARIO_PROPS_CROSSOVER };
    dialogs::Button& _m_artifactsCheck = get<dialogs::Button>(IDC_ARTIFACTS_CHECK);
    dialogs::Button& _m_spellsCheck = get<dialogs::Button>(IDC_SPELLS_CHECK);
    dialogs::Button& _m_secondarySkillsCheck = get<dialogs::Button>(IDC_SECONDARY_SKILLS_CHECK);
    dialogs::Button& _m_primarySkillsCheck = get<dialogs::Button>(IDC_PRIMARY_SKILLS_CHECK);
    dialogs::Button& _m_experienceCheck = get<dialogs::Button>(IDC_EXPERIENCE_CHECK);

    void onInit() override;
    void onOK() override;

protected:
    void OnAllButton();
    void OnNoneButton();
    void onEnable(bool bEnable) override;

private:
    void _setCrossover(const TScenarioCrossover& crossover);
    void _getCrossover(TScenarioCrossover& crossover);

    const TScenario& _m_oldScenario;
    TScenario& _m_newScenario;
    i32 _m_campaignVersion;
    bool _m_bModified;
    bool _m_bInitialized;
    dialogs::CheckList& _m_creatureList = get<dialogs::CheckList>(IDC_CREATURE_LIST);
    dialogs::CheckList& _m_artifactList = get<dialogs::CheckList>(IDC_ARTIFACT_LIST);
};

#endif
