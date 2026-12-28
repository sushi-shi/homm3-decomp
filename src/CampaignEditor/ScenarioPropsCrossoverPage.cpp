// The crossover page of the scenario properties sheet. The page shows
// nothing to edit while the scenario has no map.
#include "CampaignEditor/common.h"

#include "armygrp.h"
#include "artifact.h"
#include "CampaignEditor/Campaign.h"
#include "CampaignEditor/CampaignEditorText.h"
#include "CampaignEditor/ScenarioPropsCrossoverPage.h"

TScenarioPropsCrossoverPage::TScenarioPropsCrossoverPage(const TScenario& oldScenario, TScenario& newScenario,
                                                         i32 campaignVersion)
    : Page(TScenarioPropsCrossoverPage::IDD),
      _m_oldScenario(oldScenario),
      _m_newScenario(newScenario),
      _m_campaignVersion(campaignVersion),
      _m_bModified(false),
      _m_bInitialized(false)
{
    setText(SScenarioPropsCrossoverPageText::kCaptionStr);
    onClick(IDC_ALL_BUTTON, &TScenarioPropsCrossoverPage::OnAllButton);
    onClick(IDC_NONE_BUTTON, &TScenarioPropsCrossoverPage::OnNoneButton);
}

void TScenarioPropsCrossoverPage::update()
{
    if (_m_bInitialized) {
        _setCrossover(_m_newScenario.getCrossover());
        enable(_m_newScenario.getMap() != NULL);
    }
}

void TScenarioPropsCrossoverPage::_setCrossover(const TScenarioCrossover& crossover)
{
    _m_experienceCheck.setCheck(crossover.getBRetained(TScenarioCrossover::eRetainExperience));
    _m_primarySkillsCheck.setCheck(crossover.getBRetained(TScenarioCrossover::eRetainPrimarySkills));
    _m_secondarySkillsCheck.setCheck(crossover.getBRetained(TScenarioCrossover::eRetainSecondarySkills));
    _m_spellsCheck.setCheck(crossover.getBRetained(TScenarioCrossover::eRetainSpells));
    _m_artifactsCheck.setCheck(crossover.getBRetained(TScenarioCrossover::eRetainArtifacts));
    const std::bitset<TScenarioCrossover::kNumCreatures>& creatures = crossover.getCreatures();
    i32 count = _m_creatureList.count();
    i32 i;
    for (i = 0; i < count; i++)
        _m_creatureList.setCheck(i, creatures[_m_creatureList.itemData(i)]);
    const std::bitset<TScenarioCrossover::kNumArtifacts>& artifacts = crossover.getArtifacts();
    count = _m_artifactList.count();
    for (i = 0; i < count; i++)
        _m_artifactList.setCheck(i, artifacts[_m_artifactList.itemData(i)]);
}

void TScenarioPropsCrossoverPage::_getCrossover(TScenarioCrossover& crossover)
{
    crossover.setBRetained(TScenarioCrossover::eRetainExperience, _m_experienceCheck.check() != 0);
    crossover.setBRetained(TScenarioCrossover::eRetainPrimarySkills, _m_primarySkillsCheck.check() != 0);
    crossover.setBRetained(TScenarioCrossover::eRetainSecondarySkills, _m_secondarySkillsCheck.check() != 0);
    crossover.setBRetained(TScenarioCrossover::eRetainSpells, _m_spellsCheck.check() != 0);
    crossover.setBRetained(TScenarioCrossover::eRetainArtifacts, _m_artifactsCheck.check() != 0);
    std::bitset<TScenarioCrossover::kNumCreatures> creatures;
    i32 count = _m_creatureList.count();
    i32 i;
    for (i = 0; i < count; i++) {
        i32 creature = _m_creatureList.itemData(i);
        creatures[creature] = _m_creatureList.check(i) != 0;
    }
    crossover.setCreatures(creatures);
    std::bitset<TScenarioCrossover::kNumArtifacts> artifacts;
    count = _m_artifactList.count();
    for (i = 0; i < count; i++) {
        i32 artifact = _m_artifactList.itemData(i);
        artifacts[artifact] = _m_artifactList.check(i) != 0;
    }
    crossover.setArtifacts(artifacts);
}

void TScenarioPropsCrossoverPage::onInit()
{
    control(IDC_RETAIN_STATIC).setText(SScenarioPropsCrossoverPageText::kKeepStaticStr);
    control(IDC_EXPERIENCE_CHECK).setText(SScenarioPropsCrossoverPageText::kExperienceCheckStr);
    control(IDC_PRIMARY_SKILLS_CHECK).setText(SScenarioPropsCrossoverPageText::kPriSkillsCheckStr);
    control(IDC_SECONDARY_SKILLS_CHECK).setText(SScenarioPropsCrossoverPageText::kSecSkillsCheckStr);
    control(IDC_SPELLS_CHECK).setText(SScenarioPropsCrossoverPageText::kSpellsCheckStr);
    control(IDC_ARTIFACTS_CHECK).setText(SScenarioPropsCrossoverPageText::kArtifactsCheckStr);
    control(IDC_CREATURES_STATIC).setText(SScenarioPropsCrossoverPageText::kCreaturesStaticStr);
    control(IDC_ALL_BUTTON).setText(SScenarioPropsCrossoverPageText::kAllCreaturesButtonStr);
    control(IDC_NONE_BUTTON).setText(SScenarioPropsCrossoverPageText::kNoCreaturesButtonStr);
    control(IDC_ARTIFACTS_STATIC).setText(SScenarioPropsCrossoverPageText::kKeepArtifactsStaticStr);
    _m_bModified = false;
    Page::onInit();
    _m_creatureList.setColumnWidth(_m_creatureList.innerWidth() / 2);
    for (u32 creature = 0; creature < kNumCreatureTypes; creature++) {
        if (akCreatureTypeTraits[creature].level >= 0)
            _m_creatureList.setItemData(_m_creatureList.add(akCreatureTypeTraits[creature].m_name), creature);
    }
    _m_artifactList.setColumnWidth(_m_artifactList.innerWidth() / 2);
    u32 numArtifacts = _m_campaignVersion >= eCampaignVersionShadowOfDeath
                                    ? TScenarioCrossover::kNumArtifacts
                                    : TScenarioCrossover::kNumOldArtifacts;
    for (u32 artifact = 0; artifact < numArtifacts; artifact++) {
        if (!akArtifactTraits[artifact].m_disabled && !(akArtifactTraits[artifact].m_class & ArtifactClassSpecial))
            _m_artifactList.setItemData(_m_artifactList.add(akArtifactTraits[artifact].m_name), artifact);
    }
    _setCrossover(_m_newScenario.getCrossover());
    if (_m_newScenario.getMap() == NULL)
        enable(false);
    _m_bInitialized = true;
}

void TScenarioPropsCrossoverPage::onOK()
{
    Page::onOK();
    if (_m_newScenario.getMap() != NULL) {
        TScenarioCrossover crossover;
        _getCrossover(crossover);
        if (!(crossover == _m_newScenario.getCrossover()))
            _m_newScenario.setCrossover(crossover);
    }
    _m_bModified = _m_bModified || !(_m_newScenario.getCrossover() == _m_oldScenario.getCrossover());
}

void TScenarioPropsCrossoverPage::OnAllButton()
{
    i32 count = _m_creatureList.count();
    for (i32 i = 0; i < count; i++)
        _m_creatureList.setCheck(i, 1);
}

void TScenarioPropsCrossoverPage::OnNoneButton()
{
    i32 count = _m_creatureList.count();
    for (i32 i = 0; i < count; i++)
        _m_creatureList.setCheck(i, 0);
}

void TScenarioPropsCrossoverPage::onEnable(bool bEnable)
{
    for (dialogs::Control* pChild : children())
        pChild->enable(bEnable);
    Page::onEnable(bEnable);
}
