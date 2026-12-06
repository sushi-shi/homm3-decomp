// ScenarioPropsCrossoverPage.cpp - the crossover page of the scenario
// properties sheet. The page shows nothing to edit while the scenario
// has no map.
#include "CampaignEditor/stdafx.h"
#include "CampaignEditor/common.h"

#include <afxcmn.h>

#include "armygrp.h"
#include "artifact.h"
#include "CampaignEditor/Campaign.h"
#include "CampaignEditor/CampaignEditorText.h"
#include "CampaignEditor/ScenarioPropsCrossoverPage.h"

TScenarioPropsCrossoverPage::TScenarioPropsCrossoverPage(const TScenario& oldScenario, TScenario& newScenario,
                                                         int campaignVersion)
    : CPropertyPage(TScenarioPropsCrossoverPage::IDD),
      _m_oldScenario(oldScenario),
      _m_newScenario(newScenario),
      _m_campaignVersion(campaignVersion),
      _m_bModified(false),
      _m_bInitialized(false)
{
    m_psp.pszTitle = m_strCaption = SScenarioPropsCrossoverPageText::kCaptionStr;
    m_psp.dwFlags |= PSP_USETITLE;
}

TScenarioPropsCrossoverPage::~TScenarioPropsCrossoverPage()
{
}

void TScenarioPropsCrossoverPage::update()
{
    if (_m_bInitialized) {
        _setCrossover(_m_newScenario.getCrossover());
        EnableWindow(_m_newScenario.getMap() != NULL);
    }
}

void TScenarioPropsCrossoverPage::_setCrossover(const TScenarioCrossover& crossover)
{
    _m_experienceCheck.SetCheck(crossover.getBRetained(TScenarioCrossover::eRetainExperience));
    _m_primarySkillsCheck.SetCheck(crossover.getBRetained(TScenarioCrossover::eRetainPrimarySkills));
    _m_secondarySkillsCheck.SetCheck(crossover.getBRetained(TScenarioCrossover::eRetainSecondarySkills));
    _m_spellsCheck.SetCheck(crossover.getBRetained(TScenarioCrossover::eRetainSpells));
    _m_artifactsCheck.SetCheck(crossover.getBRetained(TScenarioCrossover::eRetainArtifacts));
    const std::bitset<TScenarioCrossover::kNumCreatures>& creatures = crossover.getCreatures();
    int count = _m_creatureList.GetCount();
    int i;
    for (i = 0; i < count; i++)
        _m_creatureList.SetCheck(i, creatures[_m_creatureList.GetItemData(i)]);
    const std::bitset<TScenarioCrossover::kNumArtifacts>& artifacts = crossover.getArtifacts();
    count = _m_artifactList.GetCount();
    for (i = 0; i < count; i++)
        _m_artifactList.SetCheck(i, artifacts[_m_artifactList.GetItemData(i)]);
}

void TScenarioPropsCrossoverPage::_getCrossover(TScenarioCrossover& crossover)
{
    crossover.setBRetained(TScenarioCrossover::eRetainExperience, _m_experienceCheck.GetCheck() != 0);
    crossover.setBRetained(TScenarioCrossover::eRetainPrimarySkills, _m_primarySkillsCheck.GetCheck() != 0);
    crossover.setBRetained(TScenarioCrossover::eRetainSecondarySkills, _m_secondarySkillsCheck.GetCheck() != 0);
    crossover.setBRetained(TScenarioCrossover::eRetainSpells, _m_spellsCheck.GetCheck() != 0);
    crossover.setBRetained(TScenarioCrossover::eRetainArtifacts, _m_artifactsCheck.GetCheck() != 0);
    std::bitset<TScenarioCrossover::kNumCreatures> creatures;
    int count = _m_creatureList.GetCount();
    int i;
    for (i = 0; i < count; i++) {
        int creature = _m_creatureList.GetItemData(i);
        creatures[creature] = _m_creatureList.GetCheck(i) != 0;
    }
    crossover.setCreatures(creatures);
    std::bitset<TScenarioCrossover::kNumArtifacts> artifacts;
    count = _m_artifactList.GetCount();
    for (i = 0; i < count; i++) {
        int artifact = _m_artifactList.GetItemData(i);
        artifacts[artifact] = _m_artifactList.GetCheck(i) != 0;
    }
    crossover.setArtifacts(artifacts);
}

void TScenarioPropsCrossoverPage::DoDataExchange(CDataExchange* pDX)
{
    DDX_Control(pDX, IDC_ARTIFACTS_CHECK, _m_artifactsCheck);
    DDX_Control(pDX, IDC_SPELLS_CHECK, _m_spellsCheck);
    DDX_Control(pDX, IDC_SECONDARY_SKILLS_CHECK, _m_secondarySkillsCheck);
    DDX_Control(pDX, IDC_PRIMARY_SKILLS_CHECK, _m_primarySkillsCheck);
    DDX_Control(pDX, IDC_EXPERIENCE_CHECK, _m_experienceCheck);
    DDX_Control(pDX, IDC_CREATURE_LIST, _m_creatureList);
    DDX_Control(pDX, IDC_ARTIFACT_LIST, _m_artifactList);
}

BEGIN_MESSAGE_MAP(TScenarioPropsCrossoverPage, CPropertyPage)
    ON_BN_CLICKED(IDC_ALL_BUTTON, OnAllButton)
    ON_BN_CLICKED(IDC_NONE_BUTTON, OnNoneButton)
    ON_WM_DESTROY()
    ON_WM_ENABLE()
END_MESSAGE_MAP()

void TScenarioPropsCrossoverPage::OnDestroy()
{
    _m_bInitialized = false;
    CPropertyPage::OnDestroy();
}

BOOL TScenarioPropsCrossoverPage::OnInitDialog()
{
    GetDlgItem(IDC_RETAIN_STATIC)->SetWindowText(SScenarioPropsCrossoverPageText::kRetainStaticStr);
    GetDlgItem(IDC_EXPERIENCE_CHECK)->SetWindowText(SScenarioPropsCrossoverPageText::kExperienceCheckStr);
    GetDlgItem(IDC_PRIMARY_SKILLS_CHECK)->SetWindowText(SScenarioPropsCrossoverPageText::kPrimarySkillsCheckStr);
    GetDlgItem(IDC_SECONDARY_SKILLS_CHECK)->SetWindowText(SScenarioPropsCrossoverPageText::kSecondarySkillsCheckStr);
    GetDlgItem(IDC_SPELLS_CHECK)->SetWindowText(SScenarioPropsCrossoverPageText::kSpellsCheckStr);
    GetDlgItem(IDC_ARTIFACTS_CHECK)->SetWindowText(SScenarioPropsCrossoverPageText::kArtifactsCheckStr);
    GetDlgItem(IDC_CREATURES_STATIC)->SetWindowText(SScenarioPropsCrossoverPageText::kCreaturesStaticStr);
    GetDlgItem(IDC_ALL_BUTTON)->SetWindowText(SScenarioPropsCrossoverPageText::kAllButtonStr);
    GetDlgItem(IDC_NONE_BUTTON)->SetWindowText(SScenarioPropsCrossoverPageText::kNoneButtonStr);
    GetDlgItem(IDC_ARTIFACTS_STATIC)->SetWindowText(SScenarioPropsCrossoverPageText::kArtifactsStaticStr);
    _m_bModified = false;
    CPropertyPage::OnInitDialog();
    CRect rect;
    _m_creatureList.GetClientRect(&rect);
    _m_creatureList.SetColumnWidth(rect.Width() / 2);
    for (unsigned int creature = 0; creature < kNumCreatureTypes; creature++) {
        if (akCreatureTypeTraits[creature].level >= 0)
            _m_creatureList.SetItemData(_m_creatureList.AddString(akCreatureTypeTraits[creature].m_name), creature);
    }
    _m_artifactList.GetClientRect(&rect);
    _m_artifactList.SetColumnWidth(rect.Width() / 2);
    unsigned int numArtifacts = _m_campaignVersion >= eCampaignVersionShadowOfDeath
                                    ? TScenarioCrossover::kNumArtifacts
                                    : TScenarioCrossover::kNumOldArtifacts;
    for (unsigned int artifact = 0; artifact < numArtifacts; artifact++) {
        if (!akArtifactTraits[artifact].m_disabled && !(akArtifactTraits[artifact].m_class & ArtifactClassSpecial))
            _m_artifactList.SetItemData(_m_artifactList.AddString(akArtifactTraits[artifact].m_name), artifact);
    }
    _setCrossover(_m_newScenario.getCrossover());
    if (_m_newScenario.getMap() == NULL)
        EnableWindow(FALSE);
    _m_bInitialized = true;
    return TRUE;
}

// Exact with the two-argument TScenarioCrossover operator== and the freshly
// read crossover on the left of the first comparison. Measured over operator
// form (member, two-argument, each with and without operator!=) and both
// operand orders at both sites.
void TScenarioPropsCrossoverPage::OnOK()
{
    CPropertyPage::OnOK();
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
    int count = _m_creatureList.GetCount();
    for (int i = 0; i < count; i++)
        _m_creatureList.SetCheck(i, BST_CHECKED);
}

void TScenarioPropsCrossoverPage::OnNoneButton()
{
    int count = _m_creatureList.GetCount();
    for (int i = 0; i < count; i++)
        _m_creatureList.SetCheck(i, BST_UNCHECKED);
}

void TScenarioPropsCrossoverPage::OnEnable(BOOL bEnable)
{
    for (CWnd* pChild = GetWindow(GW_CHILD); pChild != NULL; pChild = pChild->GetWindow(GW_HWNDNEXT))
        pChild->EnableWindow(bEnable);
    CPropertyPage::OnEnable(bEnable);
}
