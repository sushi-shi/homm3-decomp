// The quest editor: a radio per quest kind and the kind's page. A page
// reports when its quest becomes valid; the editor enables OK with the
// shown page's validity. The defeat quests list the heroes and monsters on
// the map, the bring quests their artifacts, creature stacks (one stack per
// type) and resources, a hero quest the version's heroes of a class. A
// radio is disabled when the map's version has no quest of its kind.
#include "Editor/stdafx.h"
#include "Editor/common.h"
#include "terrain.h"

#include <stdio.h>

#include <bitset>
#include <map>
#include <memory>
#include <set>

#include "adventureobjecttype.h"
#include "artifact.h"
#include "exceptions.h"
#include "objnames.h"
#include "retailobjecttype.h"
#include "va.h"
#include "Editor/Army.h"
#include "Editor/Clamp.h"
#include "Editor/DialogTemplate.h"
#include "Editor/Digits.h"
#include "Editor/EditCreatureStackDlg.h"
#include "Editor/EditQuestDlg.h"
#include "Editor/FormattedString.h"
#include "Editor/GameMap.h"
#include "Editor/GameResource.h"
#include "Editor/Hero.h"
#include "Editor/MapEditorText.h"
#include "Editor/Monster.h"
#include "Editor/Player.h"
#include "Editor/SelectArtifactDlg.h"
#include "Editor/Town.h"

namespace {
// No quest: an empty page, built from an empty template in memory.
class TQuestNoneDlg : public TQuestTypeDlg {
public:
    TQuestNoneDlg(TClient* pClient) : TQuestTypeDlg(pClient, true) {}

    virtual BOOL create(CWnd* pParent);
    virtual std::auto_ptr<TQuest> getQuest() const { return std::auto_ptr<TQuest>(NULL); }
};

// Reach an experience level, 1..s_kMaxLevel.
class TQuestAchieveExperienceLevelDlg : public TQuestTypeDlg {
public:
    enum { IDD = IDD_QUEST_EXPERIENCE_LEVEL, s_kMaxLevel = 99 };
    TQuestAchieveExperienceLevelDlg(TClient* pClient, EGameVersion mapVersion)
        : TQuestTypeDlg(pClient, false), _m_mapVersion(mapVersion) {}

    virtual void OnOK();
    virtual BOOL create(CWnd* pParent) { return Create(IDD, pParent); }
    virtual bool isAvailable() const { return _m_mapVersion >= GAME_VERSION_AB; }
    virtual std::auto_ptr<TQuest> getQuest() const;
    void setQuest(const TQuestAchieveExperienceLevel& quest);

protected:
    virtual void DoDataExchange(CDataExchange* pDX);
    virtual BOOL OnInitDialog();
    afx_msg void OnChangeLevelEdit();
    afx_msg void OnKillFocusLevelEdit();
    DECLARE_MESSAGE_MAP()

private:
    EGameVersion _m_mapVersion;
    int _m_level;
    CEdit _m_levelEdit;
    CSpinButtonCtrl _m_levelSpin;
};

// Reach a level in some primary skills, each 0..s_kMaxLevel; valid while
// one skill is above 0.
class TQuestAchievePrimarySkillLevelDlg : public TQuestTypeDlg {
public:
    enum { IDD = IDD_QUEST_PRIMARY_SKILL_LEVEL, s_kMaxLevel = kMaxPrimarySkillLevel };
    TQuestAchievePrimarySkillLevelDlg(TClient* pClient, EGameVersion mapVersion)
        : TQuestTypeDlg(pClient, false), _m_mapVersion(mapVersion), _m_bCreated(false) {}

    virtual void OnOK();
    virtual BOOL create(CWnd* pParent) { return Create(IDD, pParent); }
    virtual bool isAvailable() const { return _m_mapVersion >= GAME_VERSION_AB; }
    virtual std::auto_ptr<TQuest> getQuest() const;
    void setQuest(const TQuestAchievePrimarySkillLevel& quest);

protected:
    virtual void DoDataExchange(CDataExchange* pDX);
    virtual BOOL OnInitDialog();
    afx_msg void OnDestroy();
    afx_msg void OnChangeAttackEdit();
    afx_msg void OnChangeDefenseEdit();
    afx_msg void OnChangeSpellPowerEdit();
    afx_msg void OnChangeKnowledgeEdit();
    DECLARE_MESSAGE_MAP()

private:
    struct _TSkillControls {
        CEdit m_edit;
        CSpinButtonCtrl m_spin;
    };

    void _onLevelChange(int skill);

    EGameVersion _m_mapVersion;
    unsigned int _m_numSkills;
    TArray<int, kNumPrimarySkills> _m_aLevel;
    _TSkillControls _m_aSkillControls[kNumPrimarySkills];
    bool _m_bCreated;
};

// Defeat a hero on the map, a placed hero or one visiting a town; there
// must be one.
class TQuestDefeatHeroDlg : public TQuestTypeDlg {
public:
    enum { IDD = IDD_QUEST_DEFEAT_HERO };
    TQuestDefeatHeroDlg(TClient* pClient, const TGameMap* pMap) : TQuestTypeDlg(pClient, false), _m_pMap(pMap) {}

    virtual void OnOK();
    virtual BOOL create(CWnd* pParent) { return Create(IDD, pParent); }
    virtual bool isAvailable() const;
    virtual std::auto_ptr<TQuest> getQuest() const;
    void setQuest(const TQuestDefeatHero& quest);

protected:
    virtual void DoDataExchange(CDataExchange* pDX);
    virtual BOOL OnInitDialog();

private:
    void _addHero(const THero* pHero, bool bSecondLayer, const TTilePoint& loc);

    const TGameMap* _m_pMap;
    unsigned int _m_heroLinkID;
    CComboBox _m_heroCombo;
};

// Defeat a monster on the map; there must be one.
class TQuestDefeatMonsterDlg : public TQuestTypeDlg {
public:
    enum { IDD = IDD_QUEST_DEFEAT_MONSTER };
    TQuestDefeatMonsterDlg(TClient* pClient, const TGameMap* pMap) : TQuestTypeDlg(pClient, false), _m_pMap(pMap) {}

    virtual void OnOK();
    virtual BOOL create(CWnd* pParent) { return Create(IDD, pParent); }
    virtual bool isAvailable() const;
    virtual std::auto_ptr<TQuest> getQuest() const;
    void setQuest(const TQuestDefeatMonster& quest);

protected:
    virtual void DoDataExchange(CDataExchange* pDX);
    virtual BOOL OnInitDialog();

private:
    void _addMonster(const TMonster* pMonster, bool bSecondLayer, const TTilePoint& loc);

    const TGameMap* _m_pMap;
    unsigned int _m_monsterLinkID;
    CComboBox _m_monsterCombo;
};

// Bring artifacts, at most _getMaxArtifacts().
class TQuestBringArtifactsDlg : public TQuestTypeDlg {
public:
    enum { IDD = IDD_QUEST_BRING_ARTIFACTS };
    TQuestBringArtifactsDlg(TClient* pClient, EGameVersion mapVersion)
        : TQuestTypeDlg(pClient, false), _m_mapVersion(mapVersion) {}

    virtual void OnOK();
    virtual BOOL create(CWnd* pParent) { return Create(IDD, pParent); }
    virtual std::auto_ptr<TQuest> getQuest() const;
    void setQuest(const TQuestBringArtifacts& quest);

protected:
    virtual void DoDataExchange(CDataExchange* pDX);
    virtual BOOL OnInitDialog();
    afx_msg void OnAddButton();
    afx_msg void OnEditButton();
    afx_msg void OnRemoveButton();
    afx_msg void OnRemoveAllButton();
    afx_msg void OnSelChangeList();
    afx_msg void OnSelCancelList();
    afx_msg void OnDblclkList();
    afx_msg int OnVKeyToItem(UINT nKey, CListBox* pListBox, UINT nIndex);
    DECLARE_MESSAGE_MAP()

private:
    // Restoration of Erathia quests ask for one artifact.
    unsigned int _getMaxArtifacts() const { return _m_mapVersion < GAME_VERSION_AB ? 1 : 8; }

    EGameVersion _m_mapVersion;
    std::multiset<TArtifact> _m_artifacts;
    CListBox _m_list;
    CButton _m_addButton;
    CButton _m_editButton;
    CButton _m_removeButton;
    CButton _m_removeAllButton;
};

// Bring creature stacks, at most s_kMaxStacks, one per creature type.
class TQuestBringCreaturesDlg : public TQuestTypeDlg {
public:
    enum { IDD = IDD_QUEST_BRING_CREATURES, s_kMaxStacks = kNumArmyStacks };

    TQuestBringCreaturesDlg(TClient* pClient, EGameVersion mapVersion);

    virtual void OnOK();
    virtual BOOL create(CWnd* pParent) { return Create(IDD, pParent); }
    virtual bool isAvailable() const { return _m_mapVersion >= GAME_VERSION_AB; }
    virtual std::auto_ptr<TQuest> getQuest() const;
    void setQuest(const TQuestBringCreatures& quest);

protected:
    virtual void DoDataExchange(CDataExchange* pDX);
    virtual BOOL OnInitDialog();
    afx_msg void OnAddButton();
    afx_msg void OnEditButton();
    afx_msg void OnRemoveButton();
    afx_msg void OnRemoveAllButton();
    afx_msg void OnSelChangeList();
    afx_msg void OnSelCancelList();
    afx_msg void OnDblclkList();
    afx_msg int OnVKeyToItem(UINT nKey, CListBox* pListBox, UINT nIndex);
    DECLARE_MESSAGE_MAP()

private:
    EGameVersion _m_mapVersion;
    TQuestBringCreatures::TCreatures _m_creatures;
    std::bitset<kNumCreatureTypes> _m_abAvailableCreature;
    CListBox _m_list;
    CButton _m_addButton;
    CButton _m_editButton;
    CButton _m_removeButton;
    CButton _m_removeAllButton;
};

// Bring resources, each 0..UD_MAXVAL; valid while one is above 0.
class TQuestBringResourcesDlg : public TQuestTypeDlg {
public:
    enum { IDD = IDD_QUEST_BRING_RESOURCES };
    TQuestBringResourcesDlg(TClient* pClient, EGameVersion mapVersion)
        : TQuestTypeDlg(pClient, false), _m_mapVersion(mapVersion), _m_bCreated(false) {}

    virtual void OnOK();
    virtual BOOL create(CWnd* pParent) { return Create(IDD, pParent); }
    virtual bool isAvailable() const { return _m_mapVersion >= GAME_VERSION_AB; }
    virtual std::auto_ptr<TQuest> getQuest() const;
    void setQuest(const TQuestBringResources& quest);

protected:
    virtual void DoDataExchange(CDataExchange* pDX);
    virtual BOOL OnInitDialog();
    afx_msg void OnDestroy();
    afx_msg void OnChangeRes1Edit();
    afx_msg void OnChangeRes2Edit();
    afx_msg void OnChangeRes3Edit();
    afx_msg void OnChangeRes4Edit();
    afx_msg void OnChangeRes5Edit();
    afx_msg void OnChangeRes6Edit();
    afx_msg void OnChangeRes7Edit();
    DECLARE_MESSAGE_MAP()

private:
    struct _TResourceControls {
        CEdit m_edit;
        CSpinButtonCtrl m_spin;
    };

    void _onQuantityChange(int type);

    EGameVersion _m_mapVersion;
    unsigned int _m_numTypes;
    TArray<unsigned int, kNumGameResourceTypes> _m_aQuantity;
    _TResourceControls _m_aResourceControls[kNumGameResourceTypes];
    bool _m_bCreated;
};

// Be a hero: a class, then one of the version's heroes of the class. The
// page is offered on Shadow of Death maps only, though its class list
// would stop before the planeswalker on a map before Armageddon's Blade.
class TQuestBeASpecificHeroDlg : public TQuestTypeDlg {
public:
    enum { IDD = IDD_QUEST_BE_A_SPECIFIC_HERO };
    TQuestBeASpecificHeroDlg(TClient* pClient, const TGameMap* pMap) : TQuestTypeDlg(pClient, true), _m_pMap(pMap) {}

    virtual void OnOK();
    virtual BOOL create(CWnd* pParent) { return Create(IDD, pParent); }
    virtual bool isAvailable() const { return _m_pMap->getVersion() >= GAME_VERSION_SOD; }
    virtual std::auto_ptr<TQuest> getQuest() const;
    void setQuest(const TQuestBeASpecificHero& quest);

protected:
    virtual void DoDataExchange(CDataExchange* pDX);
    virtual BOOL OnInitDialog();
    afx_msg void OnSelChangeClassCombo();
    DECLARE_MESSAGE_MAP()

private:
    const TGameMap* _m_pMap;
    THeroID _m_heroID;
    CComboBox _m_classCombo;
    CComboBox _m_identityCombo;
};

// Belong to a player.
class TQuestBelongToASpecificPlayerDlg : public TQuestTypeDlg {
public:
    enum { IDD = IDD_QUEST_BELONG_TO_A_SPECIFIC_PLAYER };
    TQuestBelongToASpecificPlayerDlg(TClient* pClient, EGameVersion mapVersion)
        : TQuestTypeDlg(pClient, true), _m_mapVersion(mapVersion) {}

    virtual void OnOK();
    virtual BOOL create(CWnd* pParent) { return Create(IDD, pParent); }
    virtual bool isAvailable() const { return _m_mapVersion >= GAME_VERSION_SOD; }
    virtual std::auto_ptr<TQuest> getQuest() const;
    void setQuest(const TQuestBelongToASpecificPlayer& quest);

protected:
    virtual void DoDataExchange(CDataExchange* pDX);
    virtual BOOL OnInitDialog();

private:
    EGameVersion _m_mapVersion;
    TPlayer _m_player;
    CComboBox _m_playerCombo;
};
}

// The editor's pages, allocated together, one per quest kind in radio
// order.
//
//     +----------------------------------------------+
//     | Select the quest type                        |
//     | ( ) None                ( ) Bring artifacts  |
//     | ( ) Experience level    ( ) Bring creatures  |
//     | ( ) Primary skills      ( ) Bring resources  |
//     | ( ) Defeat hero         ( ) Be a hero        |
//     | ( ) Defeat monster      ( ) Belong to player |
//     | -------------------------------------------- |
//     | +------------------------------------------+ |
//     | | IDC_FRAME: every page lies here, the     | |
//     | | checked kind's page shown                | |
//     | +------------------------------------------+ |
//     | -------------------------------------------- |
//     |          [  OK  ] [Cancel] [ Help ]          |
//     +----------------------------------------------+
struct TEditQuestDlg::_TPages {
    _TPages(TQuestTypeDlg::TClient* pClient, const TGameMap* pMap);

    TQuestNoneDlg m_noneDlg;
    TQuestAchieveExperienceLevelDlg m_experienceLevelDlg;
    TQuestAchievePrimarySkillLevelDlg m_primarySkillLevelDlg;
    TQuestDefeatHeroDlg m_defeatHeroDlg;
    TQuestDefeatMonsterDlg m_defeatMonsterDlg;
    TQuestBringArtifactsDlg m_bringArtifactsDlg;
    TQuestBringCreaturesDlg m_bringCreaturesDlg;
    TQuestBringResourcesDlg m_bringResourcesDlg;
    TQuestBeASpecificHeroDlg m_beASpecificHeroDlg;
    TQuestBelongToASpecificPlayerDlg m_belongToASpecificPlayerDlg;
    TQuestTypeDlg* m_apDlg[s_kNumQuestTypes];
};

// Tell the client only when the validity changes.
void TQuestTypeDlg::_setValid(bool bValid)
{
    if (bValid != _m_bValid) {
        _m_bValid = bValid;
        _m_pClient->onValidityChanged(this, bValid);
    }
}

BOOL TQuestNoneDlg::create(CWnd* pParent)
{
    TEmptyDialogTemplate dialogTemplate;
    return CreateIndirect(&dialogTemplate, pParent);
}

BEGIN_MESSAGE_MAP(TQuestAchieveExperienceLevelDlg, TQuestTypeDlg)
    ON_EN_CHANGE(IDC_EXPERIENCE_LEVEL_EDIT, OnChangeLevelEdit)
    ON_EN_KILLFOCUS(IDC_EXPERIENCE_LEVEL_EDIT, OnKillFocusLevelEdit)
END_MESSAGE_MAP()

void TQuestAchieveExperienceLevelDlg::setQuest(const TQuestAchieveExperienceLevel& quest)
{
    _m_level = quest.getLevel();
    TFormattedString text("%d", _m_level);
    _m_levelEdit.SetWindowText(text);
}

std::auto_ptr<TQuest> TQuestAchieveExperienceLevelDlg::getQuest() const
{
    std::auto_ptr<TQuest> pQuest(new TQuestAchieveExperienceLevel(_m_level));
    if (!pQuest.get())
        throw TAllocationFailure();
    return pQuest;
}

void TQuestAchieveExperienceLevelDlg::DoDataExchange(CDataExchange* pDX)
{
    DDX_Control(pDX, IDC_EXPERIENCE_LEVEL_EDIT, _m_levelEdit);
    DDX_Control(pDX, IDC_EXPERIENCE_LEVEL_SPIN, _m_levelSpin);
}

BOOL TQuestAchieveExperienceLevelDlg::OnInitDialog()
{
    GetDlgItem(IDC_EXPERIENCE_LEVEL_STATIC)->SetWindowText(SEditQuestDlgText::kExperienceLevelStaticStr);
    _m_level = 1;
    _setValid(true);
    CDialog::OnInitDialog();
    _m_levelEdit.LimitText(TDigits<s_kMaxLevel>::getDigits());
    _m_levelSpin.SetRange(1, s_kMaxLevel);
    _m_levelEdit.SetWindowText("1");
    return TRUE;
}

void TQuestAchieveExperienceLevelDlg::OnOK()
{
    CDialog::OnOK();
    CString text;
    _m_levelEdit.GetWindowText(text);
    sscanf(text, "%d", &_m_level);
    _m_level = clamp(1, _m_level, int(s_kMaxLevel));
}

// The quest is valid while the edit reads a level in range. Notices that
// come before the edit is attached are ignored.
void TQuestAchieveExperienceLevelDlg::OnChangeLevelEdit()
{
    if (_m_levelEdit.m_hWnd != NULL) {
        int level = 0;
        CString text;
        _m_levelEdit.GetWindowText(text);
        sscanf(text, "%d", &level);
        _setValid(level >= 1 && level <= s_kMaxLevel);
    }
}

// Leaving a level out of range writes the nearest one back, 1 for text
// that is not a number, and the quest is valid again.
void TQuestAchieveExperienceLevelDlg::OnKillFocusLevelEdit()
{
    int level = 0;
    CString text;
    _m_levelEdit.GetWindowText(text);
    sscanf(text, "%d", &level);
    if (level < 1 || level > s_kMaxLevel) {
        level = clamp(1, level, int(s_kMaxLevel));
        text.Format("%d", level);
        _m_levelEdit.SetWindowText(text);
        _setValid(true);
    }
}

void TQuestAchievePrimarySkillLevelDlg::OnChangeAttackEdit()
{
    _onLevelChange(ePriSkillAttack);
}

void TQuestAchievePrimarySkillLevelDlg::OnChangeDefenseEdit()
{
    _onLevelChange(ePriSkillDefense);
}

void TQuestAchievePrimarySkillLevelDlg::OnChangeSpellPowerEdit()
{
    _onLevelChange(ePriSkillPower);
}

void TQuestAchievePrimarySkillLevelDlg::OnChangeKnowledgeEdit()
{
    _onLevelChange(ePriSkillKnowledge);
}

BEGIN_MESSAGE_MAP(TQuestAchievePrimarySkillLevelDlg, TQuestTypeDlg)
    ON_WM_DESTROY()
    ON_EN_CHANGE(IDC_ATTACK_EDIT, OnChangeAttackEdit)
    ON_EN_CHANGE(IDC_DEFENSE_EDIT, OnChangeDefenseEdit)
    ON_EN_CHANGE(IDC_SPELL_POWER_EDIT, OnChangeSpellPowerEdit)
    ON_EN_CHANGE(IDC_KNOWLEDGE_EDIT, OnChangeKnowledgeEdit)
END_MESSAGE_MAP()

struct TSkillControlIDs {
    int m_editID;
    int m_spinID;
};

// Each primary skill's edit and spin.
static const TSkillControlIDs g_questSkillControlIds[kNumPrimarySkills] = {
    { IDC_ATTACK_EDIT, IDC_ATTACK_SPIN },
    { IDC_DEFENSE_EDIT, IDC_DEFENSE_SPIN },
    { IDC_SPELL_POWER_EDIT, IDC_SPELL_POWER_SPIN },
    { IDC_KNOWLEDGE_EDIT, IDC_KNOWLEDGE_SPIN }
};

void TQuestAchievePrimarySkillLevelDlg::setQuest(const TQuestAchievePrimarySkillLevel& quest)
{
    _m_aLevel = quest.getLevels();
    _m_numSkills = 0;
    for (int skill = 0; skill < kNumPrimarySkills; skill++) {
        if (_m_aLevel[skill] > 0)
            _m_numSkills++;
        TFormattedString text("%d", _m_aLevel[skill]);
        _m_aSkillControls[skill].m_edit.SetWindowText(text);
    }
    _setValid(_m_numSkills > 0);
}

std::auto_ptr<TQuest> TQuestAchievePrimarySkillLevelDlg::getQuest() const
{
    std::auto_ptr<TQuest> pQuest(new TQuestAchievePrimarySkillLevel(_m_aLevel));
    if (!pQuest.get())
        throw TAllocationFailure();
    return pQuest;
}

// The controls are attached from the first exchange on; OnDestroy marks
// them gone again, so _onLevelChange ignores notices outside that time.
void TQuestAchievePrimarySkillLevelDlg::DoDataExchange(CDataExchange* pDX)
{
    for (unsigned int skill = 0; skill < kNumPrimarySkills; skill++) {
        DDX_Control(pDX, g_questSkillControlIds[skill].m_editID, _m_aSkillControls[skill].m_edit);
        DDX_Control(pDX, g_questSkillControlIds[skill].m_spinID, _m_aSkillControls[skill].m_spin);
    }
    if (!pDX->m_bSaveAndValidate)
        _m_bCreated = true;
}

void TQuestAchievePrimarySkillLevelDlg::OnDestroy()
{
    _m_bCreated = false;
    TQuestTypeDlg::OnDestroy();
}

BOOL TQuestAchievePrimarySkillLevelDlg::OnInitDialog()
{
    GetDlgItem(IDC_ATTACK_STATIC)->SetWindowText(SEditQuestDlgText::kAttackSkillStaticStr);
    GetDlgItem(IDC_DEFENSE_STATIC)->SetWindowText(SEditQuestDlgText::kDefenseSkillStaticStr);
    GetDlgItem(IDC_SPELL_POWER_STATIC)->SetWindowText(SEditQuestDlgText::kSpellPowerStaticStr);
    GetDlgItem(IDC_KNOWLEDGE_STATIC)->SetWindowText(SEditQuestDlgText::kKnowledgeStaticStr);
    int skill;
    for (skill = 0; skill < kNumPrimarySkills; skill++)
        _m_aLevel[skill] = 0;
    _m_numSkills = 0;
    _setValid(false);
    CDialog::OnInitDialog();
    for (skill = 0; skill < kNumPrimarySkills; skill++) {
        _m_aSkillControls[skill].m_edit.LimitText(TDigits<s_kMaxLevel>::getDigits());
        _m_aSkillControls[skill].m_edit.SetWindowText("0");
        _m_aSkillControls[skill].m_spin.SetRange(0, s_kMaxLevel);
    }
    return TRUE;
}

// The levels are kept current as the edits change.
void TQuestAchievePrimarySkillLevelDlg::OnOK()
{
}

// Keep a skill's level and the count of skills above 0; the quest becomes
// valid when the count leaves 0 and invalid when it returns to 0.
void TQuestAchievePrimarySkillLevelDlg::_onLevelChange(int skill)
{
    if (_m_bCreated) {
        int level = 0;
        CString text;
        _m_aSkillControls[skill].m_edit.GetWindowText(text);
        sscanf(text, "%d", &level);
        int oldLevel = _m_aLevel[skill];
        _m_aLevel[skill] = level;
        if (level == 0) {
            if (oldLevel != 0 && --_m_numSkills == 0)
                _setValid(false);
        } else if (oldLevel == 0 && _m_numSkills++ == 0)
            _setValid(true);
    }
}

bool TQuestDefeatHeroDlg::isAvailable() const
{
    return _m_pMap->getVersion() >= GAME_VERSION_AB && _m_heroCombo.GetCount() > 0;
}

void TQuestDefeatHeroDlg::setQuest(const TQuestDefeatHero& quest)
{
    _m_heroLinkID = quest.getHeroLinkID();
    int index;
    for (index = 0; _m_heroCombo.GetItemData(index) != _m_heroLinkID; index++)
        ;
    _m_heroCombo.SetCurSel(index);
}

std::auto_ptr<TQuest> TQuestDefeatHeroDlg::getQuest() const
{
    std::auto_ptr<TQuest> pQuest(new TQuestDefeatHero(_m_heroLinkID));
    if (!pQuest.get())
        throw TAllocationFailure();
    return pQuest;
}

// List a hero by name and class with its cell and layer, its item data the
// hero's link id. A random hero shows its custom name, if any, with the
// random hero's type name in place of a class.
void TQuestDefeatHeroDlg::_addHero(const THero* pHero, bool bSecondLayer, const TTilePoint& loc)
{
    CString heroName;
    const TIdentifiedHero* pIdentifiedHero = dynamic_cast<const TIdentifiedHero*>(pHero);
    if (pIdentifiedHero != NULL) {
        const std::string& name = pIdentifiedHero->getBCustomName()
                                      ? pIdentifiedHero->getName()
                                      : _m_pMap->getHeroPrototype(pIdentifiedHero->getHeroID()).getName();
        heroName.Format(kSpecificHeroAndClassFmtStr, name.c_str(),
                        pIdentifiedHero->getClassTraits().m_name);
    } else if (pHero->getBCustomName())
        heroName.Format(kSpecificHeroAndClassFmtStr, pHero->getName().c_str(),
                        akAdvObjectTypeTraits[RANDOM_HERO].m_name);
    else
        heroName = akAdvObjectTypeTraits[RANDOM_HERO].m_name;
    TFormattedString item(kObjectAtLocationFmtStr, (LPCTSTR)heroName, loc.x(), loc.y(), bSecondLayer);
    int index = _m_heroCombo.AddString(item);
    _m_heroCombo.SetItemData(index, pHero->getLinkID());
}

void TQuestDefeatHeroDlg::DoDataExchange(CDataExchange* pDX)
{
    DDX_Control(pDX, IDC_HERO_COMBO, _m_heroCombo);
}

// List the heroes of both layers, each at the cell it is entered from: the
// object's location less its trigger offset (the town's, for a visiting
// hero). The quest is valid when there is one.
BOOL TQuestDefeatHeroDlg::OnInitDialog()
{
    GetDlgItem(IDC_QUEST_HERO_STATIC)->SetWindowText(SEditQuestDlgText::kHeroStaticStr);
    CDialog::OnInitDialog();
    unsigned int numLayers = _m_pMap->isTwoLayer() ? 2 : 1;
    for (unsigned int layerNum = 0; layerNum < numLayers; layerNum++) {
        const TGameMap::TLayer& layer = _m_pMap->getLayer(layerNum);
        for (TGameMap::TLayer::TObjectIDIter it = layer.objectIDBegin(); it != layer.objectIDEnd(); ++it) {
            const TGameObject* pObject = layer.getPObject(*it);
            const THero* pHero = dynamic_cast<const THero*>(pObject);
            if (pHero != NULL)
                _addHero(pHero, layerNum != 0, layer.getObjectLoc(*it) - pHero->getTriggerLoc());
            else {
                const TTown* pTown = dynamic_cast<const TTown*>(pObject);
                if (pTown != NULL && pTown->getPVisitingHero() != NULL)
                    _addHero(pTown->getPVisitingHero(), layerNum != 0,
                             layer.getObjectLoc(*it) - pTown->getTriggerLoc());
            }
        }
    }
    if (_m_heroCombo.GetCount() > 0) {
        _m_heroCombo.SetCurSel(0);
        _setValid(true);
    }
    return TRUE;
}

void TQuestDefeatHeroDlg::OnOK()
{
    CDialog::OnOK();
    _m_heroLinkID = _m_heroCombo.GetItemData(_m_heroCombo.GetCurSel());
}

bool TQuestDefeatMonsterDlg::isAvailable() const
{
    return _m_pMap->getVersion() >= GAME_VERSION_AB && _m_monsterCombo.GetCount() > 0;
}

void TQuestDefeatMonsterDlg::setQuest(const TQuestDefeatMonster& quest)
{
    _m_monsterLinkID = quest.getMonsterLinkID();
    int index;
    for (index = 0; _m_monsterCombo.GetItemData(index) != _m_monsterLinkID; index++)
        ;
    _m_monsterCombo.SetCurSel(index);
}

std::auto_ptr<TQuest> TQuestDefeatMonsterDlg::getQuest() const
{
    std::auto_ptr<TQuest> pQuest(new TQuestDefeatMonster(_m_monsterLinkID));
    if (!pQuest.get())
        throw TAllocationFailure();
    return pQuest;
}

// List a monster by its army name, or as a random monster, at its cell.
void TQuestDefeatMonsterDlg::_addMonster(const TMonster* pMonster, bool bSecondLayer, const TTilePoint& loc)
{
    const char* monsterName;
    if (pMonster->getType() == MONSTER)
        monsterName = GetArmyName(pMonster->getCreatureType(), pMonster->getQuantity());
    else
        monsterName = pMonster->getQuantity() == 1 ? kRandomMonsterStr : kRandomMonstersStr;
    TFormattedString item(kObjectAtLocationFmtStr, monsterName, loc.x(), loc.y(), bSecondLayer);
    int index = _m_monsterCombo.AddString(item);
    _m_monsterCombo.SetItemData(index, pMonster->getLinkID());
}

void TQuestDefeatMonsterDlg::DoDataExchange(CDataExchange* pDX)
{
    DDX_Control(pDX, IDC_MONSTER_COMBO, _m_monsterCombo);
}

BOOL TQuestDefeatMonsterDlg::OnInitDialog()
{
    GetDlgItem(IDC_QUEST_MONSTER_STATIC)->SetWindowText(SEditQuestDlgText::kMonsterStaticStr);
    CDialog::OnInitDialog();
    unsigned int numLayers = _m_pMap->isTwoLayer() ? 2 : 1;
    for (unsigned int layerNum = 0; layerNum < numLayers; layerNum++) {
        const TGameMap::TLayer& layer = _m_pMap->getLayer(layerNum);
        for (TGameMap::TLayer::TObjectIDIter it = layer.objectIDBegin(); it != layer.objectIDEnd(); ++it) {
            const TMonster* pMonster = dynamic_cast<const TMonster*>(layer.getPObject(*it));
            if (pMonster != NULL)
                _addMonster(pMonster, layerNum != 0, layer.getObjectLoc(*it) - pMonster->getTriggerLoc());
        }
    }
    if (_m_monsterCombo.GetCount() > 0) {
        _m_monsterCombo.SetCurSel(0);
        _setValid(true);
    }
    return TRUE;
}

void TQuestDefeatMonsterDlg::OnOK()
{
    CDialog::OnOK();
    _m_monsterLinkID = _m_monsterCombo.GetItemData(_m_monsterCombo.GetCurSel());
}

BEGIN_MESSAGE_MAP(TQuestBringArtifactsDlg, TQuestTypeDlg)
    ON_BN_CLICKED(IDC_QUEST_ADD_BUTTON, OnAddButton)
    ON_BN_CLICKED(IDC_QUEST_EDIT_BUTTON, OnEditButton)
    ON_BN_CLICKED(IDC_QUEST_REMOVE_BUTTON, OnRemoveButton)
    ON_BN_CLICKED(IDC_QUEST_REMOVE_ALL_BUTTON, OnRemoveAllButton)
    ON_LBN_SELCHANGE(IDC_ARTIFACT_LIST, OnSelChangeList)
    ON_LBN_SELCANCEL(IDC_ARTIFACT_LIST, OnSelCancelList)
    ON_LBN_DBLCLK(IDC_ARTIFACT_LIST, OnDblclkList)
    ON_WM_VKEYTOITEM()
END_MESSAGE_MAP()

// List the quest's artifacts in two columns; the quest is valid with one.
void TQuestBringArtifactsDlg::setQuest(const TQuestBringArtifacts& quest)
{
    _m_list.ResetContent();
    _m_artifacts = quest.getArtifacts();
    for (std::multiset<TArtifact>::const_iterator it = _m_artifacts.begin(); it != _m_artifacts.end(); ++it)
        _m_list.SetItemData(_m_list.AddString(akArtifactTraits[*it].m_name), *it);
    int count = _m_list.GetCount();
    _m_addButton.EnableWindow(unsigned(count) < _getMaxArtifacts());
    _m_editButton.EnableWindow(FALSE);
    _m_removeButton.EnableWindow(FALSE);
    _m_removeAllButton.EnableWindow(count > 0);
    _setValid(count > 0);
}

std::auto_ptr<TQuest> TQuestBringArtifactsDlg::getQuest() const
{
    std::auto_ptr<TQuest> pQuest(new TQuestBringArtifacts(_m_artifacts));
    if (!pQuest.get())
        throw TAllocationFailure();
    return pQuest;
}

void TQuestBringArtifactsDlg::DoDataExchange(CDataExchange* pDX)
{
    DDX_Control(pDX, IDC_ARTIFACT_LIST, _m_list);
    DDX_Control(pDX, IDC_QUEST_ADD_BUTTON, _m_addButton);
    DDX_Control(pDX, IDC_QUEST_EDIT_BUTTON, _m_editButton);
    DDX_Control(pDX, IDC_QUEST_REMOVE_BUTTON, _m_removeButton);
    DDX_Control(pDX, IDC_QUEST_REMOVE_ALL_BUTTON, _m_removeAllButton);
}

BOOL TQuestBringArtifactsDlg::OnInitDialog()
{
    GetDlgItem(IDC_QUEST_ARTIFACTS_STATIC)->SetWindowText(SEditQuestDlgText::kArtifactsStaticStr);
    GetDlgItem(IDC_QUEST_ADD_BUTTON)->SetWindowText(SEditQuestDlgText::kAddButtonStr);
    GetDlgItem(IDC_QUEST_EDIT_BUTTON)->SetWindowText(SEditQuestDlgText::kEditButtonStr);
    GetDlgItem(IDC_QUEST_REMOVE_BUTTON)->SetWindowText(SEditQuestDlgText::kRemoveButtonStr);
    GetDlgItem(IDC_QUEST_REMOVE_ALL_BUTTON)->SetWindowText(SEditQuestDlgText::kRemoveAllButtonStr);
    _setValid(false);
    CDialog::OnInitDialog();
    CRect rect;
    _m_list.GetClientRect(&rect);
    _m_list.SetColumnWidth(rect.Width() / 2);
    _m_editButton.EnableWindow(FALSE);
    _m_removeButton.EnableWindow(FALSE);
    _m_removeAllButton.EnableWindow(FALSE);
    return TRUE;
}

void TQuestBringArtifactsDlg::OnOK()
{
    CDialog::OnOK();
    _m_artifacts.clear();
    int count = _m_list.GetCount();
    for (int index = 0; index < count; index++)
        _m_artifacts.insert(TArtifact(_m_list.GetItemData(index)));
}

void TQuestBringArtifactsDlg::OnAddButton()
{
    TSelectArtifactDlg dlg(this, _m_mapVersion, eArtifactNone);
    if (dlg.DoModal() == IDOK) {
        TArtifact artifact = TArtifact(dlg.getArtifact());
        _m_list.SetItemData(_m_list.AddString(akArtifactTraits[artifact].m_name), artifact);
        _m_addButton.EnableWindow(unsigned(_m_list.GetCount()) < _getMaxArtifacts());
        _m_removeAllButton.EnableWindow(TRUE);
        _setValid(true);
    }
}

void TQuestBringArtifactsDlg::OnEditButton()
{
    int index = _m_list.GetCurSel();
    TArtifact artifact = TArtifact(_m_list.GetItemData(index));
    TSelectArtifactDlg dlg(this, _m_mapVersion, artifact);
    if (dlg.DoModal() == IDOK) {
        TArtifact newArtifact = TArtifact(dlg.getArtifact());
        if (newArtifact != artifact) {
            _m_list.DeleteString(index);
            _m_list.InsertString(index, akArtifactTraits[newArtifact].m_name);
            _m_list.SetItemData(index, newArtifact);
            _m_list.SetCurSel(index);
        }
    }
}

// Remove the selected artifact and select the one that takes its place,
// or the new last one; an emptied list makes the quest invalid.
void TQuestBringArtifactsDlg::OnRemoveButton()
{
    int index = _m_list.GetCurSel();
    _m_list.DeleteString(index);
    _m_addButton.EnableWindow(TRUE);
    int count = _m_list.GetCount();
    if (count > 0)
        _m_list.SetCurSel(index < count ? index : count - 1);
    else {
        _m_editButton.EnableWindow(FALSE);
        _m_removeButton.EnableWindow(FALSE);
        _m_removeAllButton.EnableWindow(FALSE);
        _setValid(false);
    }
}

void TQuestBringArtifactsDlg::OnRemoveAllButton()
{
    int count = _m_list.GetCount();
    if (_m_list.GetCurSel() == LB_ERR)
        _m_list.SetCurSel(0);
    for (; count > 0; count--)
        OnRemoveButton();
}

void TQuestBringArtifactsDlg::OnSelChangeList()
{
    _m_editButton.EnableWindow(TRUE);
    _m_removeButton.EnableWindow(TRUE);
}

void TQuestBringArtifactsDlg::OnSelCancelList()
{
    _m_editButton.EnableWindow(FALSE);
    _m_removeButton.EnableWindow(FALSE);
}

void TQuestBringArtifactsDlg::OnDblclkList()
{
    if (_m_list.GetCurSel() != LB_ERR)
        OnEditButton();
}

// Delete removes the selected entry; -2 tells the list the key is handled.
int TQuestBringArtifactsDlg::OnVKeyToItem(UINT nKey, CListBox* pListBox, UINT nIndex)
{
    if (nKey == VK_DELETE && _m_list.GetCurSel() != LB_ERR) {
        OnRemoveButton();
        return -2;
    }
    return TQuestTypeDlg::OnVKeyToItem(nKey, pListBox, nIndex);
}

BEGIN_MESSAGE_MAP(TQuestBringCreaturesDlg, TQuestTypeDlg)
    ON_BN_CLICKED(IDC_QUEST_ADD_BUTTON, OnAddButton)
    ON_BN_CLICKED(IDC_QUEST_EDIT_BUTTON, OnEditButton)
    ON_BN_CLICKED(IDC_QUEST_REMOVE_BUTTON, OnRemoveButton)
    ON_BN_CLICKED(IDC_QUEST_REMOVE_ALL_BUTTON, OnRemoveAllButton)
    ON_LBN_SELCHANGE(IDC_QUEST_CREATURE_LIST, OnSelChangeList)
    ON_LBN_SELCANCEL(IDC_QUEST_CREATURE_LIST, OnSelCancelList)
    ON_LBN_DBLCLK(IDC_QUEST_CREATURE_LIST, OnDblclkList)
    ON_WM_VKEYTOITEM()
END_MESSAGE_MAP()

TQuestBringCreaturesDlg::TQuestBringCreaturesDlg(TClient* pClient, EGameVersion mapVersion)
    : TQuestTypeDlg(pClient, false),
      _m_mapVersion(mapVersion),
      _m_abAvailableCreature(~std::bitset<kNumCreatureTypes>())
{
}

// List the quest's stacks as "creature<TAB>quantity", each row's item data
// the creature in its low word and the quantity in its high word; a listed
// creature is no longer available.
//
// Retail bug: the buttons are not updated. Opening a bring-creatures quest
// that already asks for seven stacks leaves Add enabled, so an eighth
// stack can be added, and Remove All stays disabled until a stack is
// added.
void TQuestBringCreaturesDlg::setQuest(const TQuestBringCreatures& quest)
{
    _m_creatures = quest.getCreatures();
    _m_abAvailableCreature = ~std::bitset<kNumCreatureTypes>();
    for (TQuestBringCreatures::TCreatures::const_iterator it = _m_creatures.begin(); it != _m_creatures.end();
         ++it) {
        TCreatureType type = it->first;
        int quantity = it->second;
        TFormattedString item("%s\t%d", akCreatureTypeTraits[type].m_name, quantity);
        _m_list.SetItemData(_m_list.AddString(item), MAKELONG(type, quantity));
        _m_abAvailableCreature.set(type, false);
    }
    _setValid(true);
}

std::auto_ptr<TQuest> TQuestBringCreaturesDlg::getQuest() const
{
    std::auto_ptr<TQuest> pQuest(new TQuestBringCreatures(_m_creatures));
    if (!pQuest.get())
        throw TAllocationFailure();
    return pQuest;
}

void TQuestBringCreaturesDlg::DoDataExchange(CDataExchange* pDX)
{
    DDX_Control(pDX, IDC_QUEST_CREATURE_LIST, _m_list);
    DDX_Control(pDX, IDC_QUEST_ADD_BUTTON, _m_addButton);
    DDX_Control(pDX, IDC_QUEST_EDIT_BUTTON, _m_editButton);
    DDX_Control(pDX, IDC_QUEST_REMOVE_BUTTON, _m_removeButton);
    DDX_Control(pDX, IDC_QUEST_REMOVE_ALL_BUTTON, _m_removeAllButton);
}

BOOL TQuestBringCreaturesDlg::OnInitDialog()
{
    GetDlgItem(IDC_QUEST_CREATURE_TYPE_STATIC)->SetWindowText(SEditQuestDlgText::kCreatureTypeStaticStr);
    GetDlgItem(IDC_QUEST_QUANTITY_STATIC)->SetWindowText(SEditQuestDlgText::kQuantityStaticStr);
    GetDlgItem(IDC_QUEST_ADD_BUTTON)->SetWindowText(SEditQuestDlgText::kAddButtonStr);
    GetDlgItem(IDC_QUEST_EDIT_BUTTON)->SetWindowText(SEditQuestDlgText::kEditButtonStr);
    GetDlgItem(IDC_QUEST_REMOVE_BUTTON)->SetWindowText(SEditQuestDlgText::kRemoveButtonStr);
    GetDlgItem(IDC_QUEST_REMOVE_ALL_BUTTON)->SetWindowText(SEditQuestDlgText::kRemoveAllButtonStr);
    _setValid(false);
    CDialog::OnInitDialog();
    _m_list.SetTabStops(171);
    _m_editButton.EnableWindow(FALSE);
    _m_removeButton.EnableWindow(FALSE);
    _m_removeAllButton.EnableWindow(FALSE);
    return TRUE;
}

void TQuestBringCreaturesDlg::OnOK()
{
    CDialog::OnOK();
    _m_creatures.clear();
    int count = _m_list.GetCount();
    for (int index = 0; index < count; index++) {
        DWORD data = _m_list.GetItemData(index);
        _m_creatures[TCreatureType(LOWORD(data))] = HIWORD(data);
    }
}

void TQuestBringCreaturesDlg::OnAddButton()
{
    TEditCreatureStackDlg dlg(this, _m_mapVersion, _m_abAvailableCreature);
    if (dlg.DoModal() == IDOK) {
        TCreatureStack stack = dlg.getStack();
        TFormattedString item("%s\t%d", akCreatureTypeTraits[stack.getCreatureType()].m_name, stack.getQuantity());
        int index = _m_list.AddString(item);
        _m_list.SetItemData(index, MAKELONG(stack.getCreatureType(), stack.getQuantity()));
        _m_abAvailableCreature.set(stack.getCreatureType(), false);
        _m_addButton.EnableWindow(_m_list.GetCount() < s_kMaxStacks);
        _m_removeAllButton.EnableWindow(TRUE);
        _setValid(true);
    }
}

// A stack edited to another creature frees the old creature and takes the
// new one.
void TQuestBringCreaturesDlg::OnEditButton()
{
    int index = _m_list.GetCurSel();
    DWORD data = _m_list.GetItemData(index);
    TCreatureStack oldStack(TCreatureType(LOWORD(data)), HIWORD(data));
    TEditCreatureStackDlg dlg(this, oldStack, _m_mapVersion, _m_abAvailableCreature);
    if (dlg.DoModal() == IDOK) {
        TCreatureStack stack = dlg.getStack();
        if (!(stack == oldStack)) {
            _m_abAvailableCreature.set(oldStack.getCreatureType(), true);
            _m_list.DeleteString(index);
            TFormattedString item("%s\t%d", akCreatureTypeTraits[stack.getCreatureType()].m_name,
                                  stack.getQuantity());
            _m_list.InsertString(index, item);
            _m_list.SetItemData(index, MAKELONG(stack.getCreatureType(), stack.getQuantity()));
            _m_list.SetCurSel(index);
            _m_abAvailableCreature.set(stack.getCreatureType(), false);
        }
    }
}

void TQuestBringCreaturesDlg::OnRemoveButton()
{
    int index = _m_list.GetCurSel();
    _m_abAvailableCreature.set(LOWORD(_m_list.GetItemData(index)), true);
    _m_list.DeleteString(index);
    _m_addButton.EnableWindow(TRUE);
    int count = _m_list.GetCount();
    if (count > 0) {
        if (index >= count)
            index = count - 1;
        _m_list.SetCurSel(index);
    } else {
        _m_editButton.EnableWindow(FALSE);
        _m_removeButton.EnableWindow(FALSE);
        _m_removeAllButton.EnableWindow(FALSE);
        _setValid(false);
    }
}

void TQuestBringCreaturesDlg::OnRemoveAllButton()
{
    int count = _m_list.GetCount();
    if (_m_list.GetCurSel() == LB_ERR)
        _m_list.SetCurSel(0);
    for (; count > 0; count--)
        OnRemoveButton();
}

void TQuestBringCreaturesDlg::OnSelChangeList()
{
    _m_editButton.EnableWindow(TRUE);
    _m_removeButton.EnableWindow(TRUE);
}

void TQuestBringCreaturesDlg::OnSelCancelList()
{
    _m_editButton.EnableWindow(FALSE);
    _m_removeButton.EnableWindow(FALSE);
}

void TQuestBringCreaturesDlg::OnDblclkList()
{
    if (_m_list.GetCurSel() != LB_ERR)
        OnEditButton();
}

int TQuestBringCreaturesDlg::OnVKeyToItem(UINT nKey, CListBox* pListBox, UINT nIndex)
{
    if (nKey == VK_DELETE && _m_list.GetCurSel() != LB_ERR) {
        OnRemoveButton();
        return -2;
    }
    return TQuestTypeDlg::OnVKeyToItem(nKey, pListBox, nIndex);
}

void TQuestBringResourcesDlg::OnChangeRes1Edit()
{
    _onQuantityChange(eResourceWood);
}

void TQuestBringResourcesDlg::OnChangeRes2Edit()
{
    _onQuantityChange(eResourceMercury);
}

void TQuestBringResourcesDlg::OnChangeRes3Edit()
{
    _onQuantityChange(eResourceOre);
}

void TQuestBringResourcesDlg::OnChangeRes4Edit()
{
    _onQuantityChange(eResourceSulfur);
}

void TQuestBringResourcesDlg::OnChangeRes5Edit()
{
    _onQuantityChange(eResourceCrystal);
}

void TQuestBringResourcesDlg::OnChangeRes6Edit()
{
    _onQuantityChange(eResourceGems);
}

void TQuestBringResourcesDlg::OnChangeRes7Edit()
{
    _onQuantityChange(eResourceGold);
}

BEGIN_MESSAGE_MAP(TQuestBringResourcesDlg, TQuestTypeDlg)
    ON_WM_DESTROY()
    ON_EN_CHANGE(IDC_RESOURCE1_EDIT, OnChangeRes1Edit)
    ON_EN_CHANGE(IDC_RESOURCE2_EDIT, OnChangeRes2Edit)
    ON_EN_CHANGE(IDC_RESOURCE3_EDIT, OnChangeRes3Edit)
    ON_EN_CHANGE(IDC_RESOURCE4_EDIT, OnChangeRes4Edit)
    ON_EN_CHANGE(IDC_RESOURCE5_EDIT, OnChangeRes5Edit)
    ON_EN_CHANGE(IDC_RESOURCE6_EDIT, OnChangeRes6Edit)
    ON_EN_CHANGE(IDC_RESOURCE7_EDIT, OnChangeRes7Edit)
END_MESSAGE_MAP()

struct TResourceControlIDs {
    int m_editID;
    int m_spinID;
};

// Each resource's edit and spin.
static const TResourceControlIDs g_questResourceControlIds[kNumGameResourceTypes] = {
    { IDC_RESOURCE1_EDIT, IDC_RESOURCE1_SPIN },
    { IDC_RESOURCE2_EDIT, IDC_RESOURCE2_SPIN },
    { IDC_RESOURCE3_EDIT, IDC_RESOURCE3_SPIN },
    { IDC_RESOURCE4_EDIT, IDC_RESOURCE4_SPIN },
    { IDC_RESOURCE5_EDIT, IDC_RESOURCE5_SPIN },
    { IDC_RESOURCE6_EDIT, IDC_RESOURCE6_SPIN },
    { IDC_RESOURCE7_EDIT, IDC_RESOURCE7_SPIN }
};

void TQuestBringResourcesDlg::setQuest(const TQuestBringResources& quest)
{
    _m_aQuantity = quest.getQuantities();
    _m_numTypes = 0;
    for (int type = 0; type < kNumGameResourceTypes; type++) {
        if (_m_aQuantity[type] > 0)
            _m_numTypes++;
        TFormattedString text("%d", _m_aQuantity[type]);
        _m_aResourceControls[type].m_edit.SetWindowText(text);
    }
    _setValid(_m_numTypes > 0);
}

std::auto_ptr<TQuest> TQuestBringResourcesDlg::getQuest() const
{
    std::auto_ptr<TQuest> pQuest(new TQuestBringResources(_m_aQuantity));
    if (!pQuest.get())
        throw TAllocationFailure();
    return pQuest;
}

void TQuestBringResourcesDlg::DoDataExchange(CDataExchange* pDX)
{
    for (unsigned int type = 0; type < kNumGameResourceTypes; type++) {
        DDX_Control(pDX, g_questResourceControlIds[type].m_editID, _m_aResourceControls[type].m_edit);
        DDX_Control(pDX, g_questResourceControlIds[type].m_spinID, _m_aResourceControls[type].m_spin);
    }
    if (!pDX->m_bSaveAndValidate)
        _m_bCreated = true;
}

void TQuestBringResourcesDlg::OnDestroy()
{
    _m_bCreated = false;
    TQuestTypeDlg::OnDestroy();
}

BOOL TQuestBringResourcesDlg::OnInitDialog()
{
    GetDlgItem(IDC_QUEST_RES1_STATIC)->SetWindowText(SEditQuestDlgText::kRes0StaticStr);
    GetDlgItem(IDC_QUEST_RES2_STATIC)->SetWindowText(SEditQuestDlgText::kRes1StaticStr);
    GetDlgItem(IDC_QUEST_RES3_STATIC)->SetWindowText(SEditQuestDlgText::kRes2StaticStr);
    GetDlgItem(IDC_QUEST_RES4_STATIC)->SetWindowText(SEditQuestDlgText::kRes3StaticStr);
    GetDlgItem(IDC_QUEST_RES5_STATIC)->SetWindowText(SEditQuestDlgText::kRes4StaticStr);
    GetDlgItem(IDC_QUEST_RES6_STATIC)->SetWindowText(SEditQuestDlgText::kRes5StaticStr);
    GetDlgItem(IDC_QUEST_RES7_STATIC)->SetWindowText(SEditQuestDlgText::kRes6StaticStr);
    int type;
    for (type = 0; type < kNumGameResourceTypes; type++)
        _m_aQuantity[type] = 0;
    _m_numTypes = 0;
    _setValid(false);
    CDialog::OnInitDialog();
    for (type = 0; type < kNumGameResourceTypes; type++) {
        _m_aResourceControls[type].m_edit.LimitText(TDigits<UD_MAXVAL>::getDigits());
        _m_aResourceControls[type].m_edit.SetWindowText("0");
        _m_aResourceControls[type].m_spin.SetRange(0, UD_MAXVAL);
    }
    return TRUE;
}

// The quantities are kept current as the edits change.
void TQuestBringResourcesDlg::OnOK()
{
}

// Keep a resource's quantity and the count of resources above 0, as
// _onLevelChange does for the skills.
void TQuestBringResourcesDlg::_onQuantityChange(int type)
{
    if (_m_bCreated) {
        int quantity = 0;
        CString text;
        _m_aResourceControls[type].m_edit.GetWindowText(text);
        sscanf(text, "%d", &quantity);
        int oldQuantity = _m_aQuantity[type];
        _m_aQuantity[type] = quantity;
        if (quantity == 0) {
            if (oldQuantity != 0 && --_m_numTypes == 0)
                _setValid(false);
        } else if (oldQuantity == 0 && _m_numTypes++ == 0)
            _setValid(true);
    }
}

BEGIN_MESSAGE_MAP(TQuestBeASpecificHeroDlg, TQuestTypeDlg)
    ON_CBN_SELCHANGE(IDC_CLASS_COMBO, OnSelChangeClassCombo)
END_MESSAGE_MAP()

// Select the hero's class, refilling the hero combo when it changes, then
// the hero.
void TQuestBeASpecificHeroDlg::setQuest(const TQuestBeASpecificHero& quest)
{
    _m_heroID = THeroID(quest.getHeroID());
    THeroClass heroClass = THero::s_akTraits[_m_heroID].m_class;
    int index;
    for (index = 0; THeroClass(_m_classCombo.GetItemData(index)) != heroClass; index++)
        ;
    if (_m_classCombo.GetCurSel() != index) {
        _m_classCombo.SetCurSel(index);
        OnSelChangeClassCombo();
    }
    for (index = 0; THeroID(_m_identityCombo.GetItemData(index)) != _m_heroID; index++)
        ;
    _m_identityCombo.SetCurSel(index);
}

std::auto_ptr<TQuest> TQuestBeASpecificHeroDlg::getQuest() const
{
    std::auto_ptr<TQuest> pQuest(new TQuestBeASpecificHero(_m_heroID));
    if (!pQuest.get())
        throw TAllocationFailure();
    return pQuest;
}

void TQuestBeASpecificHeroDlg::DoDataExchange(CDataExchange* pDX)
{
    DDX_Control(pDX, IDC_CLASS_COMBO, _m_classCombo);
    DDX_Control(pDX, IDC_IDENTITY_COMBO, _m_identityCombo);
}

BOOL TQuestBeASpecificHeroDlg::OnInitDialog()
{
    GetDlgItem(IDC_PLACEHOLDER_CLASS_STATIC)->SetWindowText(SEditQuestDlgText::kClassStaticStr);
    GetDlgItem(IDC_HERO_IDENTITY_STATIC)->SetWindowText(SEditQuestDlgText::kIdentityStaticStr);
    CDialog::OnInitDialog();
    EGameVersion mapVersion = _m_pMap->getVersion();
    int numClasses = mapVersion >= GAME_VERSION_AB ? kNumHeroClasses : eClassPlaneswalker;
    for (int heroClass = 0; heroClass < numClasses; heroClass++)
        _m_classCombo.SetItemData(_m_classCombo.AddString(THero::s_akClassTraits[heroClass].m_name), heroClass);
    _m_classCombo.SetCurSel(0);
    const THero::TClassTraits& classTraits = THero::s_akClassTraits[_m_classCombo.GetItemData(0)];
    for (std::set<THeroID>::const_iterator it = classTraits.m_heroes.begin(); it != classTraits.m_heroes.end(); ++it) {
        if (THero::s_akTraits[*it].m_gameVersions.test(mapVersion))
            _m_identityCombo.SetItemData(
                _m_identityCombo.AddString(_m_pMap->getHeroPrototype(*it).getName().c_str()), *it);
    }
    _m_identityCombo.SetCurSel(0);
    _m_heroID = THeroID(_m_identityCombo.GetItemData(0));
    return TRUE;
}

void TQuestBeASpecificHeroDlg::OnOK()
{
    CDialog::OnOK();
    _m_heroID = THeroID(_m_identityCombo.GetItemData(_m_identityCombo.GetCurSel()));
}

// List the class's heroes that the map's version has and select the
// first.
void TQuestBeASpecificHeroDlg::OnSelChangeClassCombo()
{
    int heroClass = _m_classCombo.GetItemData(_m_classCombo.GetCurSel());
    _m_identityCombo.ResetContent();
    EGameVersion mapVersion = _m_pMap->getVersion();
    const THero::TClassTraits& classTraits = THero::s_akClassTraits[heroClass];
    for (std::set<THeroID>::const_iterator it = classTraits.m_heroes.begin(); it != classTraits.m_heroes.end(); ++it) {
        if (THero::s_akTraits[*it].m_gameVersions.test(mapVersion))
            _m_identityCombo.SetItemData(
                _m_identityCombo.AddString(_m_pMap->getHeroPrototype(*it).getName().c_str()), *it);
    }
    _m_identityCombo.SetCurSel(0);
}

void TQuestBelongToASpecificPlayerDlg::setQuest(const TQuestBelongToASpecificPlayer& quest)
{
    _m_player = quest.getPlayer();
    int index;
    for (index = 0; TPlayer(_m_playerCombo.GetItemData(index)) != _m_player; index++)
        ;
    _m_playerCombo.SetCurSel(index);
}

std::auto_ptr<TQuest> TQuestBelongToASpecificPlayerDlg::getQuest() const
{
    std::auto_ptr<TQuest> pQuest(new TQuestBelongToASpecificPlayer(_m_player));
    if (!pQuest.get())
        throw TAllocationFailure();
    return pQuest;
}

void TQuestBelongToASpecificPlayerDlg::DoDataExchange(CDataExchange* pDX)
{
    DDX_Control(pDX, IDC_PLAYER_COMBO, _m_playerCombo);
}

BOOL TQuestBelongToASpecificPlayerDlg::OnInitDialog()
{
    GetDlgItem(IDC_QUEST_PLAYER_STATIC)->SetWindowText(SEditQuestDlgText::kPlayerStaticStr);
    CDialog::OnInitDialog();
    for (int player = 0; player < kNumPlayers; player++)
        _m_playerCombo.SetItemData(_m_playerCombo.AddString(akPlayerTraits[player].m_pName), player);
    _m_playerCombo.SetCurSel(0);
    _m_player = TPlayer(_m_playerCombo.GetItemData(0));
    return TRUE;
}

void TQuestBelongToASpecificPlayerDlg::OnOK()
{
    CDialog::OnOK();
    _m_player = TPlayer(_m_playerCombo.GetItemData(_m_playerCombo.GetCurSel()));
}

TEditQuestDlg::_TPages::_TPages(TQuestTypeDlg::TClient* pClient, const TGameMap* pMap)
    : m_noneDlg(pClient),
      m_experienceLevelDlg(pClient, pMap->getVersion()),
      m_primarySkillLevelDlg(pClient, pMap->getVersion()),
      m_defeatHeroDlg(pClient, pMap),
      m_defeatMonsterDlg(pClient, pMap),
      m_bringArtifactsDlg(pClient, pMap->getVersion()),
      m_bringCreaturesDlg(pClient, pMap->getVersion()),
      m_bringResourcesDlg(pClient, pMap->getVersion()),
      m_beASpecificHeroDlg(pClient, pMap),
      m_belongToASpecificPlayerDlg(pClient, pMap->getVersion())
{
    m_apDlg[eQuestNone] = &m_noneDlg;
    m_apDlg[eQuestAchieveExperienceLevel] = &m_experienceLevelDlg;
    m_apDlg[eQuestAchievePrimarySkillLevel] = &m_primarySkillLevelDlg;
    m_apDlg[eQuestDefeatHero] = &m_defeatHeroDlg;
    m_apDlg[eQuestDefeatMonster] = &m_defeatMonsterDlg;
    m_apDlg[eQuestBringArtifacts] = &m_bringArtifactsDlg;
    m_apDlg[eQuestBringCreatures] = &m_bringCreaturesDlg;
    m_apDlg[eQuestBringResources] = &m_bringResourcesDlg;
    m_apDlg[eQuestBeASpecificHero] = &m_beASpecificHeroDlg;
    m_apDlg[eQuestBelongToASpecificPlayer] = &m_belongToASpecificPlayerDlg;
}

// The dialog edits a copy of the quest. It counts as destroyed until
// OnInitDialog ends, so the validity the pages set while they are created
// does not reach the OK button.
TEditQuestDlg::TEditQuestDlg(CWnd* pParent, const TQuest* pQuest, const TGameMap* pMap)
    : CDialog(TEditQuestDlg::IDD, pParent),
      _m_pMap(pMap),
      _m_bDestroyed(true)
{
    _m_questType = -1;
    _m_pPages = std::auto_ptr<_TPages>(new _TPages(this, pMap));
    if (!_m_pPages.get())
        throw TAllocationFailure();
    if (pQuest != NULL) {
        _m_pQuest = pQuest->clone();
        if (!_m_pQuest.get())
            throw TAllocationFailure();
    }
}

TEditQuestDlg::~TEditQuestDlg()
{
}

std::auto_ptr<TQuest> TEditQuestDlg::getQuest()
{
    std::auto_ptr<TQuest> pQuest(_m_pQuest);
    _m_pQuest = std::auto_ptr<TQuest>();
    return pQuest;
}

// Show a quest kind's page, check its radio and enable OK with its
// validity.
void TEditQuestDlg::_showPage(int questType)
{
    _m_pPages->m_apDlg[_m_questType]->ShowWindow(SW_HIDE);
    _m_questType = questType;
    UpdateData(FALSE);
    TQuestTypeDlg* pDlg = _m_pPages->m_apDlg[_m_questType];
    pDlg->ShowWindow(SW_SHOW);
    _m_okButton.EnableWindow(pDlg->isValid());
}

void TEditQuestDlg::visit(const TQuestAchieveExperienceLevel& quest)
{
    _m_pPages->m_experienceLevelDlg.setQuest(quest);
    _showPage(eQuestAchieveExperienceLevel);
}

void TEditQuestDlg::visit(const TQuestAchievePrimarySkillLevel& quest)
{
    _m_pPages->m_primarySkillLevelDlg.setQuest(quest);
    _showPage(eQuestAchievePrimarySkillLevel);
}

void TEditQuestDlg::visit(const TQuestDefeatHero& quest)
{
    _m_pPages->m_defeatHeroDlg.setQuest(quest);
    _showPage(eQuestDefeatHero);
}

void TEditQuestDlg::visit(const TQuestDefeatMonster& quest)
{
    _m_pPages->m_defeatMonsterDlg.setQuest(quest);
    _showPage(eQuestDefeatMonster);
}

void TEditQuestDlg::visit(const TQuestBringArtifacts& quest)
{
    _m_pPages->m_bringArtifactsDlg.setQuest(quest);
    _showPage(eQuestBringArtifacts);
}

void TEditQuestDlg::visit(const TQuestBringCreatures& quest)
{
    _m_pPages->m_bringCreaturesDlg.setQuest(quest);
    _showPage(eQuestBringCreatures);
}

void TEditQuestDlg::visit(const TQuestBringResources& quest)
{
    _m_pPages->m_bringResourcesDlg.setQuest(quest);
    _showPage(eQuestBringResources);
}

void TEditQuestDlg::visit(const TQuestBeASpecificHero& quest)
{
    _m_pPages->m_beASpecificHeroDlg.setQuest(quest);
    _showPage(eQuestBeASpecificHero);
}

void TEditQuestDlg::visit(const TQuestBelongToASpecificPlayer& quest)
{
    _m_pPages->m_belongToASpecificPlayerDlg.setQuest(quest);
    _showPage(eQuestBelongToASpecificPlayer);
}

// Each quest kind's radio.
static const int g_questTypeRadioIds[TEditQuestDlg::s_kNumQuestTypes] = {
    IDC_NONE_RADIO,
    IDC_EXPERIENCE_LEVEL_RADIO,
    IDC_PRIMARY_SKILL_LEVEL_RADIO,
    IDC_DEFEAT_HERO_RADIO,
    IDC_DEFEAT_MONSTER_RADIO,
    IDC_BRING_ARTIFACTS_RADIO,
    IDC_BRING_CREATURES_RADIO,
    IDC_BRING_RESOURCES_RADIO,
    IDC_BE_A_SPECIFIC_HERO_RADIO,
    IDC_BELONG_TO_A_SPECIFIC_PLAYER_RADIO
};

void TEditQuestDlg::DoDataExchange(CDataExchange* pDX)
{
    DDX_Control(pDX, IDOK, _m_okButton);
    DDX_Radio(pDX, IDC_NONE_RADIO, _m_questType);
    for (unsigned int questType = 0; questType < s_kNumQuestTypes; questType++)
        DDX_Control(pDX, g_questTypeRadioIds[questType], _m_aQuestTypeRadio[questType]);
}

BEGIN_MESSAGE_MAP(TEditQuestDlg, CDialog)
    ON_BN_CLICKED(IDC_NONE_RADIO, OnQuestTypeRadio)
    ON_WM_CREATE()
    ON_WM_DESTROY()
    ON_BN_CLICKED(IDC_EXPERIENCE_LEVEL_RADIO, OnQuestTypeRadio)
    ON_BN_CLICKED(IDC_PRIMARY_SKILL_LEVEL_RADIO, OnQuestTypeRadio)
    ON_BN_CLICKED(IDC_DEFEAT_HERO_RADIO, OnQuestTypeRadio)
    ON_BN_CLICKED(IDC_DEFEAT_MONSTER_RADIO, OnQuestTypeRadio)
    ON_BN_CLICKED(IDC_BRING_ARTIFACTS_RADIO, OnQuestTypeRadio)
    ON_BN_CLICKED(IDC_BRING_CREATURES_RADIO, OnQuestTypeRadio)
    ON_BN_CLICKED(IDC_BRING_RESOURCES_RADIO, OnQuestTypeRadio)
    ON_BN_CLICKED(IDC_BE_A_SPECIFIC_HERO_RADIO, OnQuestTypeRadio)
    ON_BN_CLICKED(IDC_BELONG_TO_A_SPECIFIC_PLAYER_RADIO, OnQuestTypeRadio)
END_MESSAGE_MAP()

int TEditQuestDlg::OnCreate(LPCREATESTRUCT lpCreateStruct)
{
    if (CDialog::OnCreate(lpCreateStruct) == -1)
        return -1;
    SetWindowText(SEditQuestDlgText::kCaptionStr);
    for (unsigned int questType = 0; questType < s_kNumQuestTypes; questType++) {
        if (!_m_pPages->m_apDlg[questType]->create(this))
            return -1;
    }
    return 0;
}

void TEditQuestDlg::OnDestroy()
{
    for (unsigned int questType = 0; questType < s_kNumQuestTypes; questType++)
        _m_pPages->m_apDlg[questType]->DestroyWindow();
    CDialog::OnDestroy();
    _m_bDestroyed = true;
}

// Move every page to the frame's top-left corner, after the frame and each
// other in the tab order, destroy the frame, disable the kinds the map's
// version lacks, and show the page of the quest being edited.
BOOL TEditQuestDlg::OnInitDialog()
{
    GetDlgItem(IDOK)->SetWindowText(kOKStr);
    GetDlgItem(IDCANCEL)->SetWindowText(kCancelStr);
    GetDlgItem(ID_HELP)->SetWindowText(kHelpStr);
    GetDlgItem(IDC_SELECT_QUEST_TYPE_STATIC)->SetWindowText(SEditQuestDlgText::kSelectQuestTypeStaticStr);
    GetDlgItem(IDC_NONE_RADIO)->SetWindowText(SEditQuestDlgText::kNoneRadioStr);
    GetDlgItem(IDC_EXPERIENCE_LEVEL_RADIO)->SetWindowText(SEditQuestDlgText::kExperienceLevelRadioStr);
    GetDlgItem(IDC_PRIMARY_SKILL_LEVEL_RADIO)->SetWindowText(SEditQuestDlgText::kPrimarySkillLevelRadioStr);
    GetDlgItem(IDC_DEFEAT_HERO_RADIO)->SetWindowText(SEditQuestDlgText::kDefeatHeroRadioStr);
    GetDlgItem(IDC_DEFEAT_MONSTER_RADIO)->SetWindowText(SEditQuestDlgText::kDefeatMonsterRadioStr);
    GetDlgItem(IDC_BRING_ARTIFACTS_RADIO)->SetWindowText(SEditQuestDlgText::kArtifactsRadioStr);
    GetDlgItem(IDC_BRING_CREATURES_RADIO)->SetWindowText(SEditQuestDlgText::kCreaturesRadioStr);
    GetDlgItem(IDC_BRING_RESOURCES_RADIO)->SetWindowText(SEditQuestDlgText::kResourcesRadioStr);
    GetDlgItem(IDC_BE_A_SPECIFIC_HERO_RADIO)->SetWindowText(SEditQuestDlgText::kBeHeroRadioStr);
    GetDlgItem(IDC_BELONG_TO_A_SPECIFIC_PLAYER_RADIO)->SetWindowText(SEditQuestDlgText::kBelongToPlayerRadioStr);
    _m_questType = eQuestNone;
    CDialog::OnInitDialog();
    CWnd* pFrame = GetDlgItem(IDC_FRAME);
    CRect rect;
    pFrame->GetWindowRect(&rect);
    ScreenToClient(&rect);
    const CWnd* pInsertAfter = pFrame;
    unsigned int questType;
    for (questType = 0; questType < s_kNumQuestTypes; questType++) {
        TQuestTypeDlg* pDlg = _m_pPages->m_apDlg[questType];
        pDlg->SetWindowPos(pInsertAfter, rect.left, rect.top, 0, 0, SWP_NOSIZE);
        pInsertAfter = pDlg;
    }
    pFrame->DestroyWindow();
    for (questType = 0; questType < s_kNumQuestTypes; questType++)
        _m_aQuestTypeRadio[questType].EnableWindow(_m_pPages->m_apDlg[questType]->isAvailable());
    _m_pPages->m_apDlg[eQuestNone]->ShowWindow(SW_SHOW);
    if (_m_pQuest.get() != NULL)
        _m_pQuest->accept(*this);
    _m_bDestroyed = false;
    return TRUE;
}

// Take the shown page's quest; the none page gives no quest.
void TEditQuestDlg::OnOK()
{
    CDialog::OnOK();
    TQuestTypeDlg* pDlg = _m_pPages->m_apDlg[_m_questType];
    pDlg->OnOK();
    _m_pQuest = pDlg->getQuest();
}

void TEditQuestDlg::OnQuestTypeRadio()
{
    _m_pPages->m_apDlg[_m_questType]->ShowWindow(SW_HIDE);
    UpdateData(TRUE);
    TQuestTypeDlg* pDlg = _m_pPages->m_apDlg[_m_questType];
    pDlg->ShowWindow(SW_SHOW);
    _m_okButton.EnableWindow(pDlg->isValid());
}

// Only the shown page changes once the dialog is up, so the page is not
// checked.
void TEditQuestDlg::onValidityChanged(TQuestTypeDlg* pDlg, bool bValid)
{
    if (!_m_bDestroyed)
        _m_okButton.EnableWindow(bValid);
}
