// The contents page of the black box and event property sheets. Each
// category's dialog edits a copy of the box's contents; the list dialogs
// add, edit and remove entries (Delete removes the selected one) and keep
// their add buttons enabled while there is room. A new entry goes before
// the selected one, or last when none is selected.
#include "Editor/stdafx.h"
#include "Editor/common.h"
#include "terrain.h"

#include <stdio.h>

#include <algorithm>
#include <bitset>

#include "artifact.h"
#include "va.h"
#include "Editor/BlackBoxPropsContentsPage.h"
#include "Editor/Digits.h"
#include "Editor/EditCreatureStackDlg.h"
#include "Editor/Hero.h"
#include "Editor/MapEditorText.h"
#include "Editor/ResourceQuantitiesDlg.h"
#include "Editor/SelectArtifactDlg.h"

namespace {
// The experience a box gives.
class TExperienceBonusDlg : public CDialog {
public:
    TExperienceBonusDlg(const TBlackBox* pBlackBox);

    int getExperienceBonus() const { return _m_experienceBonus; }
    bool wasModified() const { return _m_bModified; }

    enum { IDD = IDD_EXPERIENCE_BONUS };

    virtual void OnOK();

protected:
    virtual void DoDataExchange(CDataExchange* pDX);
    virtual BOOL OnInitDialog();

private:
    const TBlackBox* _m_pBlackBox;
    CEdit _m_experienceBonusEdit;
    CSpinButtonCtrl _m_experienceBonusSpin;
    int _m_experienceBonus;
    bool _m_bModified;
};

// The mana a box gives or takes.
class TManaBonusDlg : public CDialog {
public:
    TManaBonusDlg(const TBlackBox* pBlackBox);

    int getManaBonus() const { return _m_manaBonus; }
    bool wasModified() const { return _m_bModified; }

    enum { IDD = IDD_MANA_BONUS };

    virtual void OnOK();

protected:
    virtual void DoDataExchange(CDataExchange* pDX);
    virtual BOOL OnInitDialog();

private:
    const TBlackBox* _m_pBlackBox;
    CEdit _m_manaBonusEdit;
    CSpinButtonCtrl _m_manaBonusSpin;
    int _m_take;
    int _m_manaBonus;
    bool _m_bModified;
};

// The morale a box gives or takes: one radio per bonus.
class TMoraleBonusDlg : public CDialog {
public:
    TMoraleBonusDlg(const TBlackBox* pBlackBox)
        : CDialog(TMoraleBonusDlg::IDD), _m_pBlackBox(pBlackBox), _m_bModified(false) {}

    int getMoraleBonus() const { return _m_moraleBonus; }
    bool wasModified() const { return _m_bModified; }

    enum { IDD = IDD_MORALE_BONUS };

    virtual void OnOK();

protected:
    virtual void DoDataExchange(CDataExchange* pDX);
    virtual BOOL OnInitDialog();

private:
    static const int _s_kaBonus[TBlackBox::TContents::s_kMaxMoraleBonus - TBlackBox::TContents::s_kMinMoraleBonus + 1];

    const TBlackBox* _m_pBlackBox;
    int _m_bonusIndex;
    int _m_moraleBonus;
    bool _m_bModified;
};

// The luck a box gives or takes: one radio per bonus.
class TLuckBonusDlg : public CDialog {
public:
    TLuckBonusDlg(const TBlackBox* pBlackBox)
        : CDialog(TLuckBonusDlg::IDD), _m_pBlackBox(pBlackBox), _m_bModified(false) {}

    int getLuckBonus() const { return _m_luckBonus; }
    bool wasModified() const { return _m_bModified; }

    enum { IDD = IDD_LUCK_BONUS };

    virtual void OnOK();

protected:
    virtual void DoDataExchange(CDataExchange* pDX);
    virtual BOOL OnInitDialog();

private:
    static const int _s_kaBonus[TBlackBox::TContents::s_kMaxLuckBonus - TBlackBox::TContents::s_kMinLuckBonus + 1];

    const TBlackBox* _m_pBlackBox;
    int _m_bonusIndex;
    int _m_luckBonus;
    bool _m_bModified;
};

// The resources a box gives or takes: the resource quantities dialog in
// place of a frame control.
class TResourcesDlg : public CDialog {
public:
    TResourcesDlg(const TBlackBox* pBlackBox);
    virtual ~TResourcesDlg();

    const TResourceQuantities& getResourceQuantities() const
    {
        return _m_pResourceQuantitiesDlg->getResourceQuantities();
    }
    bool wasModified() const { return _m_pResourceQuantitiesDlg->wasModified(); }

    enum { IDD = IDD_RESOURCES_CONTENTS };

    virtual void OnOK();

protected:
    virtual BOOL OnInitDialog();
    afx_msg int OnCreate(LPCREATESTRUCT lpCreateStruct);
    afx_msg void OnDestroy();
    DECLARE_MESSAGE_MAP()

private:
    TResourceQuantitiesDlg* _m_pResourceQuantitiesDlg;
};

// The primary skill bonuses a box gives.
class TPrimarySkillBonusesDlg : public CDialog {
public:
    TPrimarySkillBonusesDlg(const TBlackBox* pBlackBox);

    const TPrimarySkillBonuses& getPrimarySkillBonuses() const { return _m_primarySkillBonuses; }
    bool wasModified() const { return _m_bModified; }

    enum { IDD = IDD_PRIMARY_SKILL_BONUSES };

    virtual void OnOK();

protected:
    virtual void DoDataExchange(CDataExchange* pDX);
    virtual BOOL OnInitDialog();

private:
    // One skill's edit and spin.
    struct _TSkillControls {
        CEdit m_edit;
        CSpinButtonCtrl m_spin;
    };

    const TBlackBox* _m_pBlackBox;
    bool _m_bModified;
    TPrimarySkillBonuses _m_primarySkillBonuses;
    _TSkillControls _m_aSkillControls[kNumPrimarySkills];
};

// A secondary skill and its mastery, the skill among the available ones.
class TEditSecondarySkillDlg : public CDialog {
public:
    // A new skill: the first available one, basic.
    TEditSecondarySkillDlg(CWnd* pParent, const std::bitset<kNumSecSkills>& abAvailableSkill);
    TEditSecondarySkillDlg(CWnd* pParent, const std::bitset<kNumSecSkills>& abAvailableSkill,
                           const TSecondarySkillRecord& record);

    const TSecondarySkillRecord& getRecord() const { return _m_record; }

    enum { IDD = IDD_EDIT_SECONDARY_SKILL };

protected:
    virtual void DoDataExchange(CDataExchange* pDX);
    virtual BOOL OnInitDialog();
    virtual void OnOK();
    afx_msg int OnCreate(LPCREATESTRUCT lpCreateStruct);
    DECLARE_MESSAGE_MAP()

private:
    TSecondarySkillRecord _m_record;
    std::bitset<kNumSecSkills> _m_abAvailableSkill;
    CComboBox _m_typeCombo;
    int _m_masteryIndex;
};

// The secondary skills a box gives, at most s_kMaxSecSkills.
class TSecondarySkillsDlg : public CDialog {
public:
    TSecondarySkillsDlg(const TBlackBox* pBlackBox);

    const std::vector<TSecondarySkillRecord>& getSecondarySkills() const { return _m_aSecondarySkill; }
    bool wasModified() const { return _m_bModified; }

    enum { IDD = IDD_SECONDARY_SKILLS_CONTENTS };

    virtual void OnOK();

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
    std::bitset<kNumSecSkills> _getAvailableSkills() const;

    const TBlackBox* _m_pBlackBox;
    bool _m_bModified;
    std::vector<TSecondarySkillRecord> _m_aSecondarySkill;
    CListBox _m_list;
    CButton _m_addButton;
    CButton _m_editButton;
    CButton _m_removeButton;
    CButton _m_removeAllButton;
};

// The artifacts a box gives, at most s_kMaxArtifacts.
class TArtifactsDlg : public CDialog {
public:
    TArtifactsDlg(const TBlackBox* pBlackBox, EGameVersion mapVersion);

    const std::vector<TArtifact>& getArtifacts() const { return _m_aArtifact; }
    bool wasModified() const { return _m_bModified; }

    enum { IDD = IDD_ARTIFACTS_CONTENTS };

    virtual void OnOK();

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
    const TBlackBox* _m_pBlackBox;
    EGameVersion _m_mapVersion;
    bool _m_bModified;
    std::vector<TArtifact> _m_aArtifact;
    CListBox _m_list;
    CButton _m_addButton;
    CButton _m_editButton;
    CButton _m_removeButton;
    CButton _m_removeAllButton;
};

// Picks a spell among the available ones.
class TSelectSpellDlg : public CDialog {
public:
    TSelectSpellDlg(CWnd* pParent, const std::bitset<kNumSpells>& abAvailableSpell, SpellID spell);

    SpellID getSpell() const { return _m_spell; }

    enum { IDD = IDD_SELECT_SPELL };

protected:
    virtual void DoDataExchange(CDataExchange* pDX);
    virtual BOOL OnInitDialog();
    virtual void OnOK();
    afx_msg int OnCreate(LPCREATESTRUCT lpCreateStruct);
    afx_msg void OnSelChangeList();
    afx_msg void OnSelCancelList();
    afx_msg void OnDblclkList();
    DECLARE_MESSAGE_MAP()

private:
    SpellID _m_spell;
    std::bitset<kNumSpells> _m_abAvailableSpell;
    CButton _m_okButton;
    CListBox _m_list;
};

// The spells a box gives, each at most once.
class TSpellsDlg : public CDialog {
public:
    TSpellsDlg(const TBlackBox* pBlackBox);

    const std::vector<SpellID>& getSpells() const { return _m_aSpell; }
    bool wasModified() const { return _m_bModified; }

    enum { IDD = IDD_SPELLS_CONTENTS };

    virtual void OnOK();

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
    const TBlackBox* _m_pBlackBox;
    bool _m_bModified;
    std::vector<SpellID> _m_aSpell;
    std::bitset<kNumSpells> _m_abAvailableSpell;
    CListBox _m_list;
    CButton _m_addButton;
    CButton _m_editButton;
    CButton _m_removeButton;
    CButton _m_removeAllButton;
};

// The creatures a box gives, at most s_kMaxCreatureStacks stacks.
class TCreaturesDlg : public CDialog {
public:
    TCreaturesDlg(const TBlackBox* pBlackBox, EGameVersion mapVersion);

    const std::vector<TCreatureStack>& getCreatureStacks() const { return _m_aCreatureStack; }
    bool wasModified() const { return _m_bModified; }

    enum { IDD = IDD_CREATURES_CONTENTS };

    virtual void OnOK();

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
    const TBlackBox* _m_pBlackBox;
    EGameVersion _m_mapVersion;
    bool _m_bModified;
    std::vector<TCreatureStack> _m_aCreatureStack;
    CListBox _m_list;
    CButton _m_addButton;
    CButton _m_editButton;
    CButton _m_removeButton;
    CButton _m_removeAllButton;
};
}

// The page's dialogs, allocated together.
struct TBlackBoxPropsContentsPage::_TDialogs {
    _TDialogs(const TBlackBox* pBlackBox, EGameVersion mapVersion);

    TExperienceBonusDlg m_experienceBonusDlg;
    TManaBonusDlg m_manaBonusDlg;
    TMoraleBonusDlg m_moraleBonusDlg;
    TLuckBonusDlg m_luckBonusDlg;
    TResourcesDlg m_resourcesDlg;
    TPrimarySkillBonusesDlg m_primarySkillBonusesDlg;
    TSecondarySkillsDlg m_secondarySkillsDlg;
    TArtifactsDlg m_artifactsDlg;
    TSpellsDlg m_spellsDlg;
    TCreaturesDlg m_creaturesDlg;
};

TExperienceBonusDlg::TExperienceBonusDlg(const TBlackBox* pBlackBox)
    : CDialog(TExperienceBonusDlg::IDD),
      _m_pBlackBox(pBlackBox),
      _m_bModified(false)
{
}

void TExperienceBonusDlg::DoDataExchange(CDataExchange* pDX)
{
    DDX_Control(pDX, IDC_EXPERIENCE_BONUS_EDIT, _m_experienceBonusEdit);
    DDX_Control(pDX, IDC_EXPERIENCE_BONUS_SPIN, _m_experienceBonusSpin);
}

BOOL TExperienceBonusDlg::OnInitDialog()
{
    GetDlgItem(IDC_EXPERIENCE_BONUS_STATIC)->SetWindowText(SBlackBoxPropsContentsPageText::kExperienceBonusStaticStr);
    _m_bModified = false;
    _m_experienceBonus = _m_pBlackBox->getContents().getExperienceBonus();
    CDialog::OnInitDialog();
    _m_experienceBonusEdit.LimitText(TDigits<TBlackBox::TContents::s_kMaxExperienceBonus>::getDigits());
    _m_experienceBonusSpin.SetRange(0, UD_MAXVAL);
    CString text;
    text.Format("%d", _m_experienceBonus);
    _m_experienceBonusEdit.SetWindowText(text);
    return TRUE;
}

void TExperienceBonusDlg::OnOK()
{
    CDialog::OnOK();
    CString text;
    _m_experienceBonusEdit.GetWindowText(text);
    sscanf(text, "%d", &_m_experienceBonus);
    _m_bModified = _m_bModified || _m_experienceBonus != _m_pBlackBox->getContents().getExperienceBonus();
}

TManaBonusDlg::TManaBonusDlg(const TBlackBox* pBlackBox)
    : CDialog(TManaBonusDlg::IDD),
      _m_pBlackBox(pBlackBox),
      _m_bModified(false)
{
}

void TManaBonusDlg::DoDataExchange(CDataExchange* pDX)
{
    DDX_Control(pDX, IDC_MANA_BONUS_EDIT, _m_manaBonusEdit);
    DDX_Control(pDX, IDC_MANA_BONUS_SPIN, _m_manaBonusSpin);
    DDX_Radio(pDX, IDC_GIVE_MANA_RADIO, _m_take);
}

// The give and take radios hold the bonus's sign, the edit its amount.
BOOL TManaBonusDlg::OnInitDialog()
{
    GetDlgItem(IDC_MANA_BONUS_STATIC)->SetWindowText(SBlackBoxPropsContentsPageText::kManaBonusStaticStr);
    GetDlgItem(IDC_GIVE_MANA_RADIO)->SetWindowText(SBlackBoxPropsContentsPageText::kGiveRadioStr);
    GetDlgItem(IDC_TAKE_MANA_RADIO)->SetWindowText(SBlackBoxPropsContentsPageText::kTakeRadioStr);
    _m_bModified = false;
    _m_manaBonus = _m_pBlackBox->getContents().getManaBonus();
    _m_take = _m_manaBonus < 0;
    CDialog::OnInitDialog();
    _m_manaBonusEdit.LimitText(TDigits<TBlackBox::TContents::s_kMaxManaBonus>::getDigits());
    _m_manaBonusSpin.SetRange(0, TBlackBox::TContents::s_kMaxManaBonus);
    CString text;
    text.Format("%d", _m_manaBonus < 0 ? -_m_manaBonus : _m_manaBonus);
    _m_manaBonusEdit.SetWindowText(text);
    return TRUE;
}

void TManaBonusDlg::OnOK()
{
    CDialog::OnOK();
    _m_manaBonus = 0;
    CString text;
    _m_manaBonusEdit.GetWindowText(text);
    sscanf(text, "%d", &_m_manaBonus);
    if (_m_take)
        _m_manaBonus = -_m_manaBonus;
    _m_bModified = _m_bModified || _m_manaBonus != _m_pBlackBox->getContents().getManaBonus();
}

// The bonus of each radio, in the dialog's order: none, +1 to +3, then -1
// to -3.
const int TMoraleBonusDlg::_s_kaBonus[] = { 0, 1, 2, 3, -1, -2, -3 };

void TMoraleBonusDlg::DoDataExchange(CDataExchange* pDX)
{
    DDX_Radio(pDX, IDC_NONE_RADIO, _m_bonusIndex);
}

BOOL TMoraleBonusDlg::OnInitDialog()
{
    GetDlgItem(IDC_MORALE_BONUS_STATIC)->SetWindowText(SBlackBoxPropsContentsPageText::kMoraleBonusStaticStr);
    GetDlgItem(IDC_NONE_RADIO)->SetWindowText(SBlackBoxPropsContentsPageText::kNoneRadioStr);
    GetDlgItem(IDC_PLUS_ONE_RADIO)->SetWindowText(SBlackBoxPropsContentsPageText::kPlusOneRadioStr);
    GetDlgItem(IDC_PLUS_TWO_RADIO)->SetWindowText(SBlackBoxPropsContentsPageText::kPlusTwoRadioStr);
    GetDlgItem(IDC_PLUS_THREE_RADIO)->SetWindowText(SBlackBoxPropsContentsPageText::kPlusThreeRadioStr);
    GetDlgItem(IDC_MINUS_ONE_RADIO)->SetWindowText(SBlackBoxPropsContentsPageText::kMinusOneRadioStr);
    GetDlgItem(IDC_MINUS_TWO_RADIO)->SetWindowText(SBlackBoxPropsContentsPageText::kMinusTwoRadioStr);
    GetDlgItem(IDC_MINUS_THREE_RADIO)->SetWindowText(SBlackBoxPropsContentsPageText::kMinusThreeRadioStr);
    _m_bModified = false;
    _m_moraleBonus = _m_pBlackBox->getContents().getMoraleBonus();
    _m_bonusIndex = std::find(_s_kaBonus, _s_kaBonus + sizeof(_s_kaBonus) / sizeof(_s_kaBonus[0]), _m_moraleBonus)
                    - _s_kaBonus;
    CDialog::OnInitDialog();
    return TRUE;
}

void TMoraleBonusDlg::OnOK()
{
    CDialog::OnOK();
    _m_moraleBonus = _s_kaBonus[_m_bonusIndex];
    _m_bModified = _m_bModified || _m_moraleBonus != _m_pBlackBox->getContents().getMoraleBonus();
}

// The bonus of each radio, as for morale.
const int TLuckBonusDlg::_s_kaBonus[] = { 0, 1, 2, 3, -1, -2, -3 };

void TLuckBonusDlg::DoDataExchange(CDataExchange* pDX)
{
    DDX_Radio(pDX, IDC_NONE_RADIO, _m_bonusIndex);
}

BOOL TLuckBonusDlg::OnInitDialog()
{
    GetDlgItem(IDC_LUCK_BONUS_STATIC)->SetWindowText(SBlackBoxPropsContentsPageText::kLuckBonusStaticStr);
    GetDlgItem(IDC_NONE_RADIO)->SetWindowText(SBlackBoxPropsContentsPageText::kNoneRadioStr);
    GetDlgItem(IDC_PLUS_ONE_RADIO)->SetWindowText(SBlackBoxPropsContentsPageText::kPlusOneRadioStr);
    GetDlgItem(IDC_PLUS_TWO_RADIO)->SetWindowText(SBlackBoxPropsContentsPageText::kPlusTwoRadioStr);
    GetDlgItem(IDC_PLUS_THREE_RADIO)->SetWindowText(SBlackBoxPropsContentsPageText::kPlusThreeRadioStr);
    GetDlgItem(IDC_MINUS_ONE_RADIO)->SetWindowText(SBlackBoxPropsContentsPageText::kMinusOneRadioStr);
    GetDlgItem(IDC_MINUS_TWO_RADIO)->SetWindowText(SBlackBoxPropsContentsPageText::kMinusTwoRadioStr);
    GetDlgItem(IDC_MINUS_THREE_RADIO)->SetWindowText(SBlackBoxPropsContentsPageText::kMinusThreeRadioStr);
    _m_bModified = false;
    _m_luckBonus = _m_pBlackBox->getContents().getLuckBonus();
    _m_bonusIndex = std::find(_s_kaBonus, _s_kaBonus + sizeof(_s_kaBonus) / sizeof(_s_kaBonus[0]), _m_luckBonus)
                    - _s_kaBonus;
    CDialog::OnInitDialog();
    return TRUE;
}

void TLuckBonusDlg::OnOK()
{
    CDialog::OnOK();
    _m_luckBonus = _s_kaBonus[_m_bonusIndex];
    _m_bModified = _m_bModified || _m_luckBonus != _m_pBlackBox->getContents().getLuckBonus();
}

BEGIN_MESSAGE_MAP(TResourcesDlg, CDialog)
    ON_WM_CREATE()
    ON_WM_DESTROY()
END_MESSAGE_MAP()

TResourcesDlg::TResourcesDlg(const TBlackBox* pBlackBox)
    : CDialog(TResourcesDlg::IDD),
      _m_pResourceQuantitiesDlg(NULL)
{
    _m_pResourceQuantitiesDlg = new TResourceQuantitiesDlg(pBlackBox->getContents().getResourceQuantities());
    if (!_m_pResourceQuantitiesDlg)
        throw TAllocationFailure();
}

TResourcesDlg::~TResourcesDlg()
{
    delete _m_pResourceQuantitiesDlg;
}

int TResourcesDlg::OnCreate(LPCREATESTRUCT lpCreateStruct)
{
    if (CDialog::OnCreate(lpCreateStruct) == -1
        || !_m_pResourceQuantitiesDlg->Create(TResourceQuantitiesDlg::IDD, this))
        return -1;
    return 0;
}

void TResourcesDlg::OnDestroy()
{
    _m_pResourceQuantitiesDlg->DestroyWindow();
    CDialog::OnDestroy();
}

// Move the resource quantities dialog to the frame control's place, behind
// it in the tab order, and destroy the frame.
BOOL TResourcesDlg::OnInitDialog()
{
    CDialog::OnInitDialog();
    CWnd* pFrame = GetDlgItem(IDC_FRAME);
    CRect rect;
    pFrame->GetWindowRect(&rect);
    ScreenToClient(&rect);
    _m_pResourceQuantitiesDlg->SetWindowPos(pFrame, rect.left, rect.top, 0, 0, SWP_NOSIZE);
    pFrame->DestroyWindow();
    return TRUE;
}

void TResourcesDlg::OnOK()
{
    CDialog::OnOK();
    _m_pResourceQuantitiesDlg->OnOK();
}

// Each primary skill's edit and spin.
static const int g_rewardSkillControlIds[kNumPrimarySkills][2] = {
    { IDC_ATTACK_EDIT, IDC_ATTACK_SPIN },
    { IDC_DEFENSE_EDIT, IDC_DEFENSE_SPIN },
    { IDC_SPELL_POWER_EDIT, IDC_SPELL_POWER_SPIN },
    { IDC_KNOWLEDGE_EDIT, IDC_KNOWLEDGE_SPIN }
};

TPrimarySkillBonusesDlg::TPrimarySkillBonusesDlg(const TBlackBox* pBlackBox)
    : CDialog(TPrimarySkillBonusesDlg::IDD),
      _m_pBlackBox(pBlackBox),
      _m_bModified(false)
{
}

void TPrimarySkillBonusesDlg::DoDataExchange(CDataExchange* pDX)
{
    for (unsigned int skill = 0; skill < kNumPrimarySkills; skill++) {
        DDX_Control(pDX, g_rewardSkillControlIds[skill][0], _m_aSkillControls[skill].m_edit);
        DDX_Control(pDX, g_rewardSkillControlIds[skill][1], _m_aSkillControls[skill].m_spin);
    }
}

BOOL TPrimarySkillBonusesDlg::OnInitDialog()
{
    GetDlgItem(IDC_ATTACK_BONUS_STATIC)->SetWindowText(SBlackBoxPropsContentsPageText::kAttackSkillStaticStr);
    GetDlgItem(IDC_DEFENSE_BONUS_STATIC)->SetWindowText(SBlackBoxPropsContentsPageText::kDefenseSkillStaticStr);
    GetDlgItem(IDC_SPELL_POWER_BONUS_STATIC)->SetWindowText(SBlackBoxPropsContentsPageText::kSpellPowerStaticStr);
    GetDlgItem(IDC_KNOWLEDGE_BONUS_STATIC)->SetWindowText(SBlackBoxPropsContentsPageText::kKnowledgeStaticStr);
    _m_bModified = false;
    _m_primarySkillBonuses = _m_pBlackBox->getContents().getPrimarySkillBonuses();
    CDialog::OnInitDialog();
    for (unsigned int skill = 0; skill < kNumPrimarySkills; skill++) {
        _m_aSkillControls[skill].m_edit.LimitText(TDigits<TPrimarySkillBonuses::s_kMax>::getDigits());
        CString text;
        text.Format("%d", _m_primarySkillBonuses.get(TPrimarySkill(skill)));
        _m_aSkillControls[skill].m_edit.SetWindowText(text);
        _m_aSkillControls[skill].m_spin.SetRange(0, TPrimarySkillBonuses::s_kMax);
    }
    return TRUE;
}

void TPrimarySkillBonusesDlg::OnOK()
{
    CDialog::OnOK();
    for (unsigned int skill = 0; skill < kNumPrimarySkills; skill++) {
        int bonus = 0;
        CString text;
        _m_aSkillControls[skill].m_edit.GetWindowText(text);
        sscanf(text, "%d", &bonus);
        _m_primarySkillBonuses.set(TPrimarySkill(skill), bonus);
    }
    _m_bModified = _m_bModified || _m_primarySkillBonuses != _m_pBlackBox->getContents().getPrimarySkillBonuses();
}

BEGIN_MESSAGE_MAP(TEditSecondarySkillDlg, CDialog)
    ON_WM_CREATE()
END_MESSAGE_MAP()

static TSecondarySkillRecord getFirstAvailableSkill(const std::bitset<kNumSecSkills>& abAvailableSkill);

TEditSecondarySkillDlg::TEditSecondarySkillDlg(CWnd* pParent, const std::bitset<kNumSecSkills>& abAvailableSkill)
    : CDialog(TEditSecondarySkillDlg::IDD, pParent),
      _m_record(getFirstAvailableSkill(abAvailableSkill)),
      _m_abAvailableSkill(abAvailableSkill)
{
}

// An existing skill, which stays available to itself.
TEditSecondarySkillDlg::TEditSecondarySkillDlg(CWnd* pParent, const std::bitset<kNumSecSkills>& abAvailableSkill,
                                               const TSecondarySkillRecord& record)
    : CDialog(TEditSecondarySkillDlg::IDD, pParent),
      _m_record(record),
      _m_abAvailableSkill(abAvailableSkill)
{
    _m_abAvailableSkill[record.getType()] = true;
}

// The first available skill at basic mastery. Some skill must be available.
static TSecondarySkillRecord getFirstAvailableSkill(const std::bitset<kNumSecSkills>& abAvailableSkill)
{
    unsigned int skill = 0;
    while (!abAvailableSkill.test(skill))
        skill++;
    return TSecondarySkillRecord(TSecondarySkill(skill), eMasteryBasic);
}

void TEditSecondarySkillDlg::DoDataExchange(CDataExchange* pDX)
{
    DDX_Control(pDX, IDC_TYPE_COMBO, _m_typeCombo);
    DDX_Radio(pDX, IDC_BASIC_RADIO, _m_masteryIndex);
}

int TEditSecondarySkillDlg::OnCreate(LPCREATESTRUCT lpCreateStruct)
{
    if (CDialog::OnCreate(lpCreateStruct) == -1)
        return -1;
    SetWindowText(kEditSecondarySkillCaptionStr);
    return 0;
}

// The type combo lists the available skills; the mastery radios run from
// basic to expert.
BOOL TEditSecondarySkillDlg::OnInitDialog()
{
    GetDlgItem(IDOK)->SetWindowText(kOKStr);
    GetDlgItem(IDCANCEL)->SetWindowText(kCancelStr);
    GetDlgItem(ID_HELP)->SetWindowText(kHelpStr);
    GetDlgItem(IDC_TYPE_STATIC)->SetWindowText(SEditSecondarySkillDlgText::kTypeStaticStr);
    GetDlgItem(IDC_MASTERY_STATIC)->SetWindowText(SEditSecondarySkillDlgText::kMasteryStaticStr);
    GetDlgItem(IDC_BASIC_RADIO)->SetWindowText(SEditSecondarySkillDlgText::kBasicRadioStr);
    GetDlgItem(IDC_ADVANCED_RADIO)->SetWindowText(SEditSecondarySkillDlgText::kAdvancedRadioStr);
    GetDlgItem(IDC_EXPERT_RADIO)->SetWindowText(SEditSecondarySkillDlgText::kExpertRadioStr);
    _m_masteryIndex = _m_record.getMastery() - eMasteryBasic;
    CDialog::OnInitDialog();
    for (unsigned int skill = 0; skill < kNumSecSkills; skill++) {
        if (_m_abAvailableSkill[skill])
            _m_typeCombo.SetItemData(_m_typeCombo.AddString(THero::s_akSecondarySkillTraits[skill].m_name), skill);
    }
    int index = 0;
    while (_m_typeCombo.GetItemData(index) != _m_record.getType())
        index++;
    _m_typeCombo.SetCurSel(index);
    return TRUE;
}

void TEditSecondarySkillDlg::OnOK()
{
    CDialog::OnOK();
    _m_record = TSecondarySkillRecord(TSecondarySkill(_m_typeCombo.GetItemData(_m_typeCombo.GetCurSel())),
                                      TSkillMastery(_m_masteryIndex + eMasteryBasic));
}

BEGIN_MESSAGE_MAP(TSecondarySkillsDlg, CDialog)
    ON_BN_CLICKED(IDC_SEC_SKILLS_ADD_BUTTON, OnAddButton)
    ON_BN_CLICKED(IDC_SEC_SKILLS_EDIT_BUTTON, OnEditButton)
    ON_BN_CLICKED(IDC_SEC_SKILLS_REMOVE_BUTTON, OnRemoveButton)
    ON_BN_CLICKED(IDC_SEC_SKILLS_REMOVE_ALL_BUTTON, OnRemoveAllButton)
    ON_LBN_SELCHANGE(IDC_SEC_SKILLS_LIST, OnSelChangeList)
    ON_LBN_SELCANCEL(IDC_SEC_SKILLS_LIST, OnSelCancelList)
    ON_LBN_DBLCLK(IDC_SEC_SKILLS_LIST, OnDblclkList)
    ON_WM_VKEYTOITEM()
END_MESSAGE_MAP()

// A list row: the skill's name, a tab, then its mastery.
static CString getSecondarySkillText(TSecondarySkill skill, TSkillMastery mastery)
{
    return CString(THero::s_akSecondarySkillTraits[skill].m_name) + "\t"
           + THero::s_akSkillMasteryTraits[mastery - eMasteryBasic].m_name;
}

TSecondarySkillsDlg::TSecondarySkillsDlg(const TBlackBox* pBlackBox)
    : CDialog(TSecondarySkillsDlg::IDD),
      _m_pBlackBox(pBlackBox),
      _m_bModified(false)
{
}

// The skills not in the list yet.
std::bitset<kNumSecSkills> TSecondarySkillsDlg::_getAvailableSkills() const
{
    std::bitset<kNumSecSkills> abAvailableSkill;
    abAvailableSkill.set();
    int count = _m_list.GetCount();
    for (int index = 0; index < count; index++)
        abAvailableSkill.set(LOWORD(_m_list.GetItemData(index)), false);
    return abAvailableSkill;
}

void TSecondarySkillsDlg::DoDataExchange(CDataExchange* pDX)
{
    DDX_Control(pDX, IDC_SEC_SKILLS_LIST, _m_list);
    DDX_Control(pDX, IDC_SEC_SKILLS_ADD_BUTTON, _m_addButton);
    DDX_Control(pDX, IDC_SEC_SKILLS_EDIT_BUTTON, _m_editButton);
    DDX_Control(pDX, IDC_SEC_SKILLS_REMOVE_BUTTON, _m_removeButton);
    DDX_Control(pDX, IDC_SEC_SKILLS_REMOVE_ALL_BUTTON, _m_removeAllButton);
}

// List the box's skills. Each row's item data holds the skill in its low
// word and the mastery in its high word.
BOOL TSecondarySkillsDlg::OnInitDialog()
{
    GetDlgItem(IDC_SECONDARY_SKILL_STATIC)->SetWindowText(SBlackBoxPropsContentsPageText::kSecondarySkillStaticStr);
    GetDlgItem(IDC_MASTERY_STATIC)->SetWindowText(SBlackBoxPropsContentsPageText::kMasteryStaticStr);
    GetDlgItem(IDC_SEC_SKILLS_ADD_BUTTON)->SetWindowText(SBlackBoxPropsContentsPageText::kAddButtonStr);
    GetDlgItem(IDC_SEC_SKILLS_EDIT_BUTTON)->SetWindowText(SBlackBoxPropsContentsPageText::kEditButtonStr);
    GetDlgItem(IDC_SEC_SKILLS_REMOVE_BUTTON)->SetWindowText(SBlackBoxPropsContentsPageText::kRemoveButtonStr);
    GetDlgItem(IDC_SEC_SKILLS_REMOVE_ALL_BUTTON)->SetWindowText(SBlackBoxPropsContentsPageText::kRemoveAllButtonStr);
    _m_bModified = false;
    _m_aSecondarySkill = _m_pBlackBox->getContents().getSecondarySkills();
    CDialog::OnInitDialog();
    // The mastery column's tab stop, in dialog units.
    int tabStop = 171;
    _m_list.SetTabStops(1, &tabStop);
    for (std::vector<TSecondarySkillRecord>::const_iterator it = _m_aSecondarySkill.begin();
         it != _m_aSecondarySkill.end(); ++it) {
        int index = _m_list.AddString(getSecondarySkillText(it->getType(), it->getMastery()));
        _m_list.SetItemData(index, MAKELONG(it->getType(), it->getMastery()));
    }
    _m_list.SetCurSel(-1);
    _m_addButton.EnableWindow(_m_list.GetCount() < TBlackBox::TContents::s_kMaxSecSkills);
    _m_editButton.EnableWindow(FALSE);
    _m_removeButton.EnableWindow(FALSE);
    _m_removeAllButton.EnableWindow(_m_list.GetCount() > 0);
    return TRUE;
}

void TSecondarySkillsDlg::OnOK()
{
    CDialog::OnOK();
    _m_aSecondarySkill.clear();
    int count = _m_list.GetCount();
    _m_aSecondarySkill.reserve(count);
    for (int index = 0; index < count; index++) {
        DWORD data = _m_list.GetItemData(index);
        _m_aSecondarySkill.push_back(TSecondarySkillRecord(TSecondarySkill(LOWORD(data)), TSkillMastery(HIWORD(data))));
    }
    _m_bModified = _m_bModified || _m_aSecondarySkill != _m_pBlackBox->getContents().getSecondarySkills();
}

void TSecondarySkillsDlg::OnAddButton()
{
    TEditSecondarySkillDlg dlg(this, _getAvailableSkills());
    if (dlg.DoModal() == IDOK) {
        CString text = getSecondarySkillText(dlg.getRecord().getType(), dlg.getRecord().getMastery());
        int index = _m_list.GetCurSel();
        int newIndex;
        if (index == LB_ERR)
            newIndex = _m_list.AddString(text);
        else {
            _m_list.InsertString(index, text);
            newIndex = index;
        }
        _m_list.SetItemData(newIndex, MAKELONG(dlg.getRecord().getType(), dlg.getRecord().getMastery()));
        if (_m_list.GetCount() >= TBlackBox::TContents::s_kMaxSecSkills)
            _m_addButton.EnableWindow(FALSE);
        _m_removeAllButton.EnableWindow(TRUE);
    }
}

void TSecondarySkillsDlg::OnEditButton()
{
    int index = _m_list.GetCurSel();
    DWORD data = _m_list.GetItemData(index);
    TSecondarySkillRecord record(TSecondarySkill(LOWORD(data)), TSkillMastery(HIWORD(data)));
    TEditSecondarySkillDlg dlg(this, _getAvailableSkills(), record);
    if (dlg.DoModal() == IDOK
        && (dlg.getRecord().getType() != record.getType() || dlg.getRecord().getMastery() != record.getMastery())) {
        _m_list.DeleteString(index);
        _m_list.InsertString(index, getSecondarySkillText(dlg.getRecord().getType(), dlg.getRecord().getMastery()));
        _m_list.SetItemData(index, MAKELONG(dlg.getRecord().getType(), dlg.getRecord().getMastery()));
        _m_list.SetCurSel(index);
    }
}

// Remove the selected entry and select the one that takes its place, or
// the new last one. An emptied list leaves only Add enabled, and focused.
void TSecondarySkillsDlg::OnRemoveButton()
{
    int index = _m_list.GetCurSel();
    _m_list.DeleteString(index);
    int count = _m_list.GetCount();
    if (count > 0) {
        if (count < TBlackBox::TContents::s_kMaxSecSkills)
            _m_addButton.EnableWindow(TRUE);
        _m_list.SetCurSel(index < count ? index : count - 1);
    } else {
        _m_addButton.EnableWindow(TRUE);
        _m_editButton.EnableWindow(FALSE);
        _m_removeButton.EnableWindow(FALSE);
        _m_removeAllButton.EnableWindow(FALSE);
        GotoDlgCtrl(&_m_addButton);
    }
}

// Remove every entry through OnRemoveButton, from the selected one or the
// first.
void TSecondarySkillsDlg::OnRemoveAllButton()
{
    int count = _m_list.GetCount();
    if (_m_list.GetCurSel() == LB_ERR)
        _m_list.SetCurSel(0);
    for (; count > 0; count--)
        OnRemoveButton();
}

void TSecondarySkillsDlg::OnSelChangeList()
{
    _m_editButton.EnableWindow(TRUE);
    _m_removeButton.EnableWindow(TRUE);
}

void TSecondarySkillsDlg::OnSelCancelList()
{
    _m_editButton.EnableWindow(FALSE);
    _m_removeButton.EnableWindow(FALSE);
}

void TSecondarySkillsDlg::OnDblclkList()
{
    if (_m_list.GetCurSel() != LB_ERR)
        OnEditButton();
}

// Delete removes the selected entry; -2 tells the list the key is handled.
int TSecondarySkillsDlg::OnVKeyToItem(UINT nKey, CListBox* pListBox, UINT nIndex)
{
    if (nKey == VK_DELETE && _m_list.GetCurSel() != LB_ERR) {
        OnRemoveButton();
        return -2;
    }
    return CDialog::OnVKeyToItem(nKey, pListBox, nIndex);
}

BEGIN_MESSAGE_MAP(TArtifactsDlg, CDialog)
    ON_BN_CLICKED(IDC_ARTIFACTS_ADD_BUTTON, OnAddButton)
    ON_BN_CLICKED(IDC_ARTIFACTS_EDIT_BUTTON, OnEditButton)
    ON_BN_CLICKED(IDC_ARTIFACTS_REMOVE_BUTTON, OnRemoveButton)
    ON_BN_CLICKED(IDC_ARTIFACTS_REMOVE_ALL_BUTTON, OnRemoveAllButton)
    ON_LBN_SELCHANGE(IDC_ARTIFACT_LIST, OnSelChangeList)
    ON_LBN_SELCANCEL(IDC_ARTIFACT_LIST, OnSelCancelList)
    ON_LBN_DBLCLK(IDC_ARTIFACT_LIST, OnDblclkList)
    ON_WM_VKEYTOITEM()
END_MESSAGE_MAP()

TArtifactsDlg::TArtifactsDlg(const TBlackBox* pBlackBox, EGameVersion mapVersion)
    : CDialog(TArtifactsDlg::IDD),
      _m_pBlackBox(pBlackBox),
      _m_mapVersion(mapVersion),
      _m_bModified(false)
{
}

void TArtifactsDlg::DoDataExchange(CDataExchange* pDX)
{
    DDX_Control(pDX, IDC_ARTIFACT_LIST, _m_list);
    DDX_Control(pDX, IDC_ARTIFACTS_ADD_BUTTON, _m_addButton);
    DDX_Control(pDX, IDC_ARTIFACTS_EDIT_BUTTON, _m_editButton);
    DDX_Control(pDX, IDC_ARTIFACTS_REMOVE_BUTTON, _m_removeButton);
    DDX_Control(pDX, IDC_ARTIFACTS_REMOVE_ALL_BUTTON, _m_removeAllButton);
}

// List the box's artifacts in two columns, each row's item data its
// artifact.
BOOL TArtifactsDlg::OnInitDialog()
{
    GetDlgItem(IDC_ARTIFACTS_STATIC)->SetWindowText(SBlackBoxPropsContentsPageText::kArtifactsStaticStr);
    GetDlgItem(IDC_ARTIFACTS_ADD_BUTTON)->SetWindowText(SBlackBoxPropsContentsPageText::kAddButtonStr);
    GetDlgItem(IDC_ARTIFACTS_EDIT_BUTTON)->SetWindowText(SBlackBoxPropsContentsPageText::kEditButtonStr);
    GetDlgItem(IDC_ARTIFACTS_REMOVE_BUTTON)->SetWindowText(SBlackBoxPropsContentsPageText::kRemoveButtonStr);
    GetDlgItem(IDC_ARTIFACTS_REMOVE_ALL_BUTTON)->SetWindowText(SBlackBoxPropsContentsPageText::kRemoveAllButtonStr);
    _m_bModified = false;
    _m_aArtifact = _m_pBlackBox->getContents().getArtifacts();
    CDialog::OnInitDialog();
    CRect rect;
    _m_list.GetClientRect(&rect);
    _m_list.SetColumnWidth(rect.Width() / 2);
    for (std::vector<TArtifact>::const_iterator it = _m_aArtifact.begin(); it != _m_aArtifact.end(); ++it)
        _m_list.SetItemData(_m_list.AddString(akArtifactTraits[*it].m_name), *it);
    _m_list.SetCurSel(-1);
    _m_addButton.EnableWindow(_m_list.GetCount() < TBlackBox::TContents::s_kMaxArtifacts);
    _m_editButton.EnableWindow(FALSE);
    _m_removeButton.EnableWindow(FALSE);
    _m_removeAllButton.EnableWindow(_m_list.GetCount() > 0);
    return TRUE;
}

void TArtifactsDlg::OnOK()
{
    CDialog::OnOK();
    _m_aArtifact.clear();
    int count = _m_list.GetCount();
    _m_aArtifact.reserve(count);
    for (int index = 0; index < count; index++) {
        TArtifact artifact = TArtifact(_m_list.GetItemData(index));
        _m_aArtifact.push_back(artifact);
    }
    _m_bModified = _m_bModified || _m_aArtifact != _m_pBlackBox->getContents().getArtifacts();
}

void TArtifactsDlg::OnAddButton()
{
    TSelectArtifactDlg dlg(this, _m_mapVersion, eArtifactNone);
    if (dlg.DoModal() == IDOK) {
        TArtifact artifact = TArtifact(dlg.getArtifact());
        int index = _m_list.GetCurSel();
        int newIndex;
        if (index == LB_ERR)
            newIndex = _m_list.AddString(akArtifactTraits[artifact].m_name);
        else {
            _m_list.InsertString(index, akArtifactTraits[artifact].m_name);
            newIndex = index;
        }
        _m_list.SetItemData(newIndex, artifact);
        if (_m_list.GetCount() >= TBlackBox::TContents::s_kMaxArtifacts)
            _m_addButton.EnableWindow(FALSE);
        _m_removeAllButton.EnableWindow(TRUE);
    }
}

void TArtifactsDlg::OnEditButton()
{
    int index = _m_list.GetCurSel();
    TArtifact artifact = TArtifact(_m_list.GetItemData(_m_list.GetCurSel()));
    TSelectArtifactDlg dlg(this, _m_mapVersion, artifact);
    if (dlg.DoModal() == IDOK && dlg.getArtifact() != artifact) {
        artifact = TArtifact(dlg.getArtifact());
        _m_list.DeleteString(index);
        _m_list.InsertString(index, akArtifactTraits[artifact].m_name);
        _m_list.SetItemData(index, artifact);
        _m_list.SetCurSel(index);
    }
}

void TArtifactsDlg::OnRemoveButton()
{
    int index = _m_list.GetCurSel();
    _m_list.DeleteString(index);
    int count = _m_list.GetCount();
    if (count > 0) {
        if (count < TBlackBox::TContents::s_kMaxArtifacts)
            _m_addButton.EnableWindow(TRUE);
        _m_list.SetCurSel(index < count ? index : count - 1);
    } else {
        _m_addButton.EnableWindow(TRUE);
        _m_editButton.EnableWindow(FALSE);
        _m_removeButton.EnableWindow(FALSE);
        _m_removeAllButton.EnableWindow(FALSE);
        GotoDlgCtrl(&_m_addButton);
    }
}

void TArtifactsDlg::OnRemoveAllButton()
{
    int count = _m_list.GetCount();
    if (_m_list.GetCurSel() == LB_ERR)
        _m_list.SetCurSel(0);
    for (; count > 0; count--)
        OnRemoveButton();
}

void TArtifactsDlg::OnSelChangeList()
{
    _m_editButton.EnableWindow(TRUE);
    _m_removeButton.EnableWindow(TRUE);
}

void TArtifactsDlg::OnSelCancelList()
{
    _m_editButton.EnableWindow(FALSE);
    _m_removeButton.EnableWindow(FALSE);
}

void TArtifactsDlg::OnDblclkList()
{
    if (_m_list.GetCurSel() != LB_ERR)
        OnEditButton();
}

int TArtifactsDlg::OnVKeyToItem(UINT nKey, CListBox* pListBox, UINT nIndex)
{
    if (nKey == VK_DELETE && _m_list.GetCurSel() != LB_ERR) {
        OnRemoveButton();
        return -2;
    }
    return CDialog::OnVKeyToItem(nKey, pListBox, nIndex);
}

BEGIN_MESSAGE_MAP(TSelectSpellDlg, CDialog)
    ON_WM_CREATE()
    ON_LBN_SELCHANGE(IDC_SPELL_LIST, OnSelChangeList)
    ON_LBN_SELCANCEL(IDC_SPELL_LIST, OnSelCancelList)
    ON_LBN_DBLCLK(IDC_SPELL_LIST, OnDblclkList)
END_MESSAGE_MAP()

// The spell being changed, if any, stays available to itself.
TSelectSpellDlg::TSelectSpellDlg(CWnd* pParent, const std::bitset<kNumSpells>& abAvailableSpell, SpellID spell)
    : CDialog(TSelectSpellDlg::IDD, pParent),
      _m_spell(spell),
      _m_abAvailableSpell(abAvailableSpell)
{
    if (_m_spell != eSpellNone)
        _m_abAvailableSpell.set(_m_spell, true);
}

void TSelectSpellDlg::DoDataExchange(CDataExchange* pDX)
{
    DDX_Control(pDX, IDOK, _m_okButton);
    DDX_Control(pDX, IDC_SPELL_LIST, _m_list);
}

int TSelectSpellDlg::OnCreate(LPCREATESTRUCT lpCreateStruct)
{
    if (CDialog::OnCreate(lpCreateStruct) == -1)
        return -1;
    SetWindowText(kSelectSpellCaptionStr);
    return 0;
}

// List the available spells, never one disabled by default or one of no
// school, and select the current spell. With none selected OK is disabled.
BOOL TSelectSpellDlg::OnInitDialog()
{
    GetDlgItem(IDOK)->SetWindowText(kOKStr);
    GetDlgItem(IDCANCEL)->SetWindowText(kCancelStr);
    GetDlgItem(ID_HELP)->SetWindowText(kHelpStr);
    CDialog::OnInitDialog();
    for (unsigned int spell = 0; spell < kNumSpells; spell++) {
        if (!(akSpellTraits[spell].m_flags & SPELL_FLAG_DISABLED_BY_DEFAULT) && akSpellTraits[spell].m_school != const_invalid_school
            && _m_abAvailableSpell[spell])
            _m_list.SetItemData(_m_list.AddString(akSpellTraits[spell].m_name), spell);
    }
    if (_m_spell != eSpellNone) {
        int index = 0;
        while (_m_list.GetItemData(index) != _m_spell)
            index++;
        _m_list.SetCurSel(index);
        _m_list.SetTopIndex(index);
    } else {
        _m_okButton.EnableWindow(FALSE);
    }
    return TRUE;
}

void TSelectSpellDlg::OnOK()
{
    CDialog::OnOK();
    _m_spell = SpellID(_m_list.GetItemData(_m_list.GetCurSel()));
}

void TSelectSpellDlg::OnSelChangeList()
{
    _m_okButton.EnableWindow(TRUE);
}

void TSelectSpellDlg::OnSelCancelList()
{
    _m_okButton.EnableWindow(FALSE);
}

void TSelectSpellDlg::OnDblclkList()
{
    if (_m_list.GetCurSel() != LB_ERR)
        OnOK();
}

BEGIN_MESSAGE_MAP(TSpellsDlg, CDialog)
    ON_BN_CLICKED(IDC_SPELLS_ADD_BUTTON, OnAddButton)
    ON_BN_CLICKED(IDC_SPELLS_EDIT_BUTTON, OnEditButton)
    ON_BN_CLICKED(IDC_SPELLS_REMOVE_BUTTON, OnRemoveButton)
    ON_BN_CLICKED(IDC_SPELLS_REMOVE_ALL_BUTTON, OnRemoveAllButton)
    ON_LBN_SELCHANGE(IDC_SPELL_LIST, OnSelChangeList)
    ON_LBN_SELCANCEL(IDC_SPELL_LIST, OnSelCancelList)
    ON_LBN_DBLCLK(IDC_SPELL_LIST, OnDblclkList)
    ON_WM_VKEYTOITEM()
END_MESSAGE_MAP()

TSpellsDlg::TSpellsDlg(const TBlackBox* pBlackBox)
    : CDialog(TSpellsDlg::IDD),
      _m_pBlackBox(pBlackBox),
      _m_bModified(false)
{
}

void TSpellsDlg::DoDataExchange(CDataExchange* pDX)
{
    DDX_Control(pDX, IDC_SPELL_LIST, _m_list);
    DDX_Control(pDX, IDC_SPELLS_ADD_BUTTON, _m_addButton);
    DDX_Control(pDX, IDC_SPELLS_EDIT_BUTTON, _m_editButton);
    DDX_Control(pDX, IDC_SPELLS_REMOVE_BUTTON, _m_removeButton);
    DDX_Control(pDX, IDC_SPELLS_REMOVE_ALL_BUTTON, _m_removeAllButton);
}

// List the box's spells in two columns. A spell is available while it is
// not in the list; one disabled by default or of no school never is, and
// Add stays enabled while any spell is available.
BOOL TSpellsDlg::OnInitDialog()
{
    GetDlgItem(IDC_CONTENTS_SPELLS_STATIC)->SetWindowText(SBlackBoxPropsContentsPageText::kSpellsStaticStr);
    GetDlgItem(IDC_SPELLS_ADD_BUTTON)->SetWindowText(SBlackBoxPropsContentsPageText::kAddButtonStr);
    GetDlgItem(IDC_SPELLS_EDIT_BUTTON)->SetWindowText(SBlackBoxPropsContentsPageText::kEditButtonStr);
    GetDlgItem(IDC_SPELLS_REMOVE_BUTTON)->SetWindowText(SBlackBoxPropsContentsPageText::kRemoveButtonStr);
    GetDlgItem(IDC_SPELLS_REMOVE_ALL_BUTTON)->SetWindowText(SBlackBoxPropsContentsPageText::kRemoveAllButtonStr);
    _m_bModified = false;
    _m_aSpell = _m_pBlackBox->getContents().getSpells();
    _m_abAvailableSpell.set();
    for (unsigned int spell = 0; spell < kNumSpells; spell++) {
        if ((akSpellTraits[spell].m_flags & SPELL_FLAG_DISABLED_BY_DEFAULT) || akSpellTraits[spell].m_school == const_invalid_school)
            _m_abAvailableSpell.set(spell, false);
    }
    CDialog::OnInitDialog();
    CRect rect;
    _m_list.GetClientRect(&rect);
    _m_list.SetColumnWidth(rect.Width() / 2);
    for (std::vector<SpellID>::const_iterator it = _m_aSpell.begin(); it != _m_aSpell.end(); ++it) {
        _m_abAvailableSpell[*it] = false;
        _m_list.SetItemData(_m_list.AddString(akSpellTraits[*it].m_name), *it);
    }
    _m_list.SetCurSel(-1);
    _m_addButton.EnableWindow(_m_abAvailableSpell.any());
    _m_editButton.EnableWindow(FALSE);
    _m_removeButton.EnableWindow(FALSE);
    _m_removeAllButton.EnableWindow(_m_list.GetCount() > 0);
    return TRUE;
}

void TSpellsDlg::OnOK()
{
    CDialog::OnOK();
    _m_aSpell.clear();
    int count = _m_list.GetCount();
    _m_aSpell.reserve(count);
    for (int index = 0; index < count; index++) {
        SpellID spell = SpellID(_m_list.GetItemData(index));
        _m_aSpell.push_back(spell);
    }
    _m_bModified = _m_bModified || _m_aSpell != _m_pBlackBox->getContents().getSpells();
}

void TSpellsDlg::OnAddButton()
{
    TSelectSpellDlg dlg(this, _m_abAvailableSpell, eSpellNone);
    if (dlg.DoModal() == IDOK) {
        SpellID spell = dlg.getSpell();
        _m_abAvailableSpell.set(spell, false);
        int index = _m_list.GetCurSel();
        int newIndex;
        if (index == LB_ERR)
            newIndex = _m_list.AddString(akSpellTraits[spell].m_name);
        else {
            _m_list.InsertString(index, akSpellTraits[spell].m_name);
            newIndex = index;
        }
        _m_list.SetItemData(newIndex, spell);
        if (!_m_abAvailableSpell.any())
            _m_addButton.EnableWindow(FALSE);
        _m_removeAllButton.EnableWindow(TRUE);
    }
}

void TSpellsDlg::OnEditButton()
{
    int index = _m_list.GetCurSel();
    SpellID spell = SpellID(_m_list.GetItemData(_m_list.GetCurSel()));
    TSelectSpellDlg dlg(this, _m_abAvailableSpell, spell);
    if (dlg.DoModal() == IDOK && dlg.getSpell() != spell) {
        SpellID newSpell = dlg.getSpell();
        _m_list.DeleteString(index);
        _m_abAvailableSpell.set(spell, true);
        _m_abAvailableSpell.set(newSpell, false);
        _m_list.InsertString(index, akSpellTraits[newSpell].m_name);
        _m_list.SetItemData(index, newSpell);
        _m_list.SetCurSel(index);
    }
}

void TSpellsDlg::OnRemoveButton()
{
    int index = _m_list.GetCurSel();
    SpellID spell = SpellID(_m_list.GetItemData(index));
    _m_list.DeleteString(index);
    _m_abAvailableSpell.set(spell, true);
    int count = _m_list.GetCount();
    if (count > 0) {
        _m_list.SetCurSel(index < count ? index : count - 1);
        if (_m_abAvailableSpell.any())
            _m_addButton.EnableWindow(TRUE);
    } else {
        _m_addButton.EnableWindow(TRUE);
        _m_editButton.EnableWindow(FALSE);
        _m_removeButton.EnableWindow(FALSE);
        _m_removeAllButton.EnableWindow(FALSE);
        GotoDlgCtrl(&_m_addButton);
    }
}

void TSpellsDlg::OnRemoveAllButton()
{
    int count = _m_list.GetCount();
    if (_m_list.GetCurSel() == LB_ERR)
        _m_list.SetCurSel(0);
    for (; count > 0; count--)
        OnRemoveButton();
}

void TSpellsDlg::OnSelChangeList()
{
    _m_editButton.EnableWindow(TRUE);
    _m_removeButton.EnableWindow(TRUE);
}

void TSpellsDlg::OnSelCancelList()
{
    _m_editButton.EnableWindow(FALSE);
    _m_removeButton.EnableWindow(FALSE);
}

void TSpellsDlg::OnDblclkList()
{
    if (_m_list.GetCurSel() != LB_ERR)
        OnEditButton();
}

int TSpellsDlg::OnVKeyToItem(UINT nKey, CListBox* pListBox, UINT nIndex)
{
    if (nKey == VK_DELETE && _m_list.GetCurSel() != LB_ERR) {
        OnRemoveButton();
        return -2;
    }
    return CDialog::OnVKeyToItem(nKey, pListBox, nIndex);
}

BEGIN_MESSAGE_MAP(TCreaturesDlg, CDialog)
    ON_BN_CLICKED(IDC_CREATURES_ADD_BUTTON, OnAddButton)
    ON_BN_CLICKED(IDC_CREATURES_EDIT_BUTTON, OnEditButton)
    ON_BN_CLICKED(IDC_CREATURES_REMOVE_BUTTON, OnRemoveButton)
    ON_BN_CLICKED(IDC_CREATURES_REMOVE_ALL_BUTTON, OnRemoveAllButton)
    ON_LBN_SELCHANGE(IDC_CREATURES_LIST, OnSelChangeList)
    ON_LBN_SELCANCEL(IDC_CREATURES_LIST, OnSelCancelList)
    ON_LBN_DBLCLK(IDC_CREATURES_LIST, OnDblclkList)
    ON_WM_VKEYTOITEM()
END_MESSAGE_MAP()

// A list row: the creature's name, a tab, then the quantity.
static CString getCreatureStackText(TCreatureType creature, unsigned int quantity)
{
    CString quantityText;
    quantityText.Format("%d", quantity);
    return CString(akCreatureTypeTraits[creature].m_name) + "\t" + quantityText;
}

TCreaturesDlg::TCreaturesDlg(const TBlackBox* pBlackBox, EGameVersion mapVersion)
    : CDialog(TCreaturesDlg::IDD),
      _m_pBlackBox(pBlackBox),
      _m_mapVersion(mapVersion),
      _m_bModified(false)
{
}

void TCreaturesDlg::DoDataExchange(CDataExchange* pDX)
{
    DDX_Control(pDX, IDC_CREATURES_LIST, _m_list);
    DDX_Control(pDX, IDC_CREATURES_ADD_BUTTON, _m_addButton);
    DDX_Control(pDX, IDC_CREATURES_EDIT_BUTTON, _m_editButton);
    DDX_Control(pDX, IDC_CREATURES_REMOVE_BUTTON, _m_removeButton);
    DDX_Control(pDX, IDC_CREATURES_REMOVE_ALL_BUTTON, _m_removeAllButton);
}

// List the box's stacks. Each row's item data holds the creature in its
// low word and the quantity in its high word.
BOOL TCreaturesDlg::OnInitDialog()
{
    GetDlgItem(IDC_CREATURE_TYPE_STATIC)->SetWindowText(SBlackBoxPropsContentsPageText::kCreatureTypeStaticStr);
    GetDlgItem(IDC_QUANTITY_STATIC)->SetWindowText(SBlackBoxPropsContentsPageText::kQuantityStaticStr);
    GetDlgItem(IDC_CREATURES_ADD_BUTTON)->SetWindowText(SBlackBoxPropsContentsPageText::kAddButtonStr);
    GetDlgItem(IDC_CREATURES_EDIT_BUTTON)->SetWindowText(SBlackBoxPropsContentsPageText::kEditButtonStr);
    GetDlgItem(IDC_CREATURES_REMOVE_BUTTON)->SetWindowText(SBlackBoxPropsContentsPageText::kRemoveButtonStr);
    GetDlgItem(IDC_CREATURES_REMOVE_ALL_BUTTON)->SetWindowText(SBlackBoxPropsContentsPageText::kRemoveAllButtonStr);
    _m_bModified = false;
    _m_aCreatureStack = _m_pBlackBox->getContents().getCreatureStacks();
    CDialog::OnInitDialog();
    // The quantity column's tab stop, in dialog units.
    int tabStop = 171;
    _m_list.SetTabStops(1, &tabStop);
    for (std::vector<TCreatureStack>::const_iterator it = _m_aCreatureStack.begin(); it != _m_aCreatureStack.end();
         ++it) {
        int index = _m_list.AddString(getCreatureStackText(it->getCreatureType(), it->getQuantity()));
        _m_list.SetItemData(index, MAKELONG(it->getCreatureType(), it->getQuantity()));
    }
    _m_list.SetCurSel(-1);
    _m_addButton.EnableWindow(_m_list.GetCount() < TBlackBox::TContents::s_kMaxCreatureStacks);
    _m_editButton.EnableWindow(FALSE);
    _m_removeButton.EnableWindow(FALSE);
    _m_removeAllButton.EnableWindow(_m_list.GetCount() > 0);
    return TRUE;
}

void TCreaturesDlg::OnOK()
{
    CDialog::OnOK();
    _m_aCreatureStack.clear();
    int count = _m_list.GetCount();
    _m_aCreatureStack.reserve(count);
    for (int index = 0; index < count; index++) {
        DWORD data = _m_list.GetItemData(index);
        _m_aCreatureStack.push_back(TCreatureStack(TCreatureType(LOWORD(data)), HIWORD(data)));
    }
    _m_bModified = _m_bModified || _m_aCreatureStack != _m_pBlackBox->getContents().getCreatureStacks();
}

// Any creature may be added, in any number of stacks up to the limit.
void TCreaturesDlg::OnAddButton()
{
    TEditCreatureStackDlg dlg(this, _m_mapVersion, ~std::bitset<kNumCreatureTypes>(0));
    if (dlg.DoModal() == IDOK) {
        int index = _m_list.GetCurSel();
        int newIndex;
        if (index == LB_ERR)
            newIndex = _m_list.AddString(
                getCreatureStackText(dlg.getStack().getCreatureType(), dlg.getStack().getQuantity()));
        else {
            _m_list.InsertString(index,
                                 getCreatureStackText(dlg.getStack().getCreatureType(), dlg.getStack().getQuantity()));
            newIndex = index;
        }
        _m_list.SetItemData(newIndex, MAKELONG(dlg.getStack().getCreatureType(), dlg.getStack().getQuantity()));
        if (_m_list.GetCount() >= TBlackBox::TContents::s_kMaxCreatureStacks)
            _m_addButton.EnableWindow(FALSE);
        _m_removeAllButton.EnableWindow(TRUE);
    }
}

void TCreaturesDlg::OnEditButton()
{
    int index = _m_list.GetCurSel();
    DWORD data = _m_list.GetItemData(index);
    TCreatureStack stack(TCreatureType(LOWORD(data)), HIWORD(data));
    TEditCreatureStackDlg dlg(this, stack, _m_mapVersion, ~std::bitset<kNumCreatureTypes>(0));
    if (dlg.DoModal() == IDOK
        && (dlg.getStack().getCreatureType() != stack.getCreatureType()
            || dlg.getStack().getQuantity() != stack.getQuantity())) {
        _m_list.DeleteString(index);
        _m_list.InsertString(index, getCreatureStackText(dlg.getStack().getCreatureType(), dlg.getStack().getQuantity()));
        _m_list.SetItemData(index, MAKELONG(dlg.getStack().getCreatureType(), dlg.getStack().getQuantity()));
        _m_list.SetCurSel(index);
    }
}

void TCreaturesDlg::OnRemoveButton()
{
    int index = _m_list.GetCurSel();
    _m_list.DeleteString(index);
    int count = _m_list.GetCount();
    if (count > 0) {
        if (count < TBlackBox::TContents::s_kMaxCreatureStacks)
            _m_addButton.EnableWindow(TRUE);
        _m_list.SetCurSel(index < count ? index : count - 1);
    } else {
        _m_addButton.EnableWindow(TRUE);
        _m_editButton.EnableWindow(FALSE);
        _m_removeButton.EnableWindow(FALSE);
        _m_removeAllButton.EnableWindow(FALSE);
        GotoDlgCtrl(&_m_addButton);
    }
}

void TCreaturesDlg::OnRemoveAllButton()
{
    int count = _m_list.GetCount();
    if (_m_list.GetCurSel() == LB_ERR)
        _m_list.SetCurSel(0);
    for (; count > 0; count--)
        OnRemoveButton();
}

void TCreaturesDlg::OnSelChangeList()
{
    _m_editButton.EnableWindow(TRUE);
    _m_removeButton.EnableWindow(TRUE);
}

void TCreaturesDlg::OnSelCancelList()
{
    _m_editButton.EnableWindow(FALSE);
    _m_removeButton.EnableWindow(FALSE);
}

void TCreaturesDlg::OnDblclkList()
{
    if (_m_list.GetCurSel() != LB_ERR)
        OnEditButton();
}

int TCreaturesDlg::OnVKeyToItem(UINT nKey, CListBox* pListBox, UINT nIndex)
{
    if (nKey == VK_DELETE && _m_list.GetCurSel() != LB_ERR) {
        OnRemoveButton();
        return -2;
    }
    return CDialog::OnVKeyToItem(nKey, pListBox, nIndex);
}

// The category dialogs, in the combo's order.
TBlackBoxPropsContentsPage::TBlackBoxPropsContentsPage(const TBlackBox* pBlackBox, EGameVersion mapVersion,
                                                       UINT nIDHelp)
    : CPropertyPage(TBlackBoxPropsContentsPage::IDD),
      _m_pDialogs(NULL)
{
    m_psp.pszTitle = m_strCaption = kContentsPageCaptionStr;
    m_psp.dwFlags |= PSP_USETITLE;
    m_nIDHelp = nIDHelp;
    _m_pDialogs = new _TDialogs(pBlackBox, mapVersion);
    if (!_m_pDialogs)
        throw TAllocationFailure();
    _m_apCategoryDlg[0] = &_m_pDialogs->m_experienceBonusDlg;
    _m_apCategoryDlg[1] = &_m_pDialogs->m_manaBonusDlg;
    _m_apCategoryDlg[2] = &_m_pDialogs->m_moraleBonusDlg;
    _m_apCategoryDlg[3] = &_m_pDialogs->m_luckBonusDlg;
    _m_apCategoryDlg[4] = &_m_pDialogs->m_resourcesDlg;
    _m_apCategoryDlg[5] = &_m_pDialogs->m_primarySkillBonusesDlg;
    _m_apCategoryDlg[6] = &_m_pDialogs->m_secondarySkillsDlg;
    _m_apCategoryDlg[7] = &_m_pDialogs->m_artifactsDlg;
    _m_apCategoryDlg[8] = &_m_pDialogs->m_spellsDlg;
    _m_apCategoryDlg[9] = &_m_pDialogs->m_creaturesDlg;
}

TBlackBoxPropsContentsPage::_TDialogs::_TDialogs(const TBlackBox* pBlackBox, EGameVersion mapVersion)
    : m_experienceBonusDlg(pBlackBox),
      m_manaBonusDlg(pBlackBox),
      m_moraleBonusDlg(pBlackBox),
      m_luckBonusDlg(pBlackBox),
      m_resourcesDlg(pBlackBox),
      m_primarySkillBonusesDlg(pBlackBox),
      m_secondarySkillsDlg(pBlackBox),
      m_artifactsDlg(pBlackBox, mapVersion),
      m_spellsDlg(pBlackBox),
      m_creaturesDlg(pBlackBox, mapVersion)
{
}

TBlackBoxPropsContentsPage::~TBlackBoxPropsContentsPage()
{
    delete _m_pDialogs;
}

int TBlackBoxPropsContentsPage::getExperienceBonus() const
{
    return _m_pDialogs->m_experienceBonusDlg.getExperienceBonus();
}

int TBlackBoxPropsContentsPage::getManaBonus() const
{
    return _m_pDialogs->m_manaBonusDlg.getManaBonus();
}

int TBlackBoxPropsContentsPage::getMoraleBonus() const
{
    return _m_pDialogs->m_moraleBonusDlg.getMoraleBonus();
}

int TBlackBoxPropsContentsPage::getLuckBonus() const
{
    return _m_pDialogs->m_luckBonusDlg.getLuckBonus();
}

const TResourceQuantities& TBlackBoxPropsContentsPage::getResourceQuantities() const
{
    return _m_pDialogs->m_resourcesDlg.getResourceQuantities();
}

const TPrimarySkillBonuses& TBlackBoxPropsContentsPage::getPrimarySkillBonuses() const
{
    return _m_pDialogs->m_primarySkillBonusesDlg.getPrimarySkillBonuses();
}

const std::vector<TSecondarySkillRecord>& TBlackBoxPropsContentsPage::getSecondarySkills() const
{
    return _m_pDialogs->m_secondarySkillsDlg.getSecondarySkills();
}

const std::vector<TArtifact>& TBlackBoxPropsContentsPage::getArtifacts() const
{
    return _m_pDialogs->m_artifactsDlg.getArtifacts();
}

const std::vector<SpellID>& TBlackBoxPropsContentsPage::getSpells() const
{
    return _m_pDialogs->m_spellsDlg.getSpells();
}

const std::vector<TCreatureStack>& TBlackBoxPropsContentsPage::getCreatureStacks() const
{
    return _m_pDialogs->m_creaturesDlg.getCreatureStacks();
}

bool TBlackBoxPropsContentsPage::wasModified() const
{
    return _m_pDialogs->m_experienceBonusDlg.wasModified() || _m_pDialogs->m_manaBonusDlg.wasModified()
           || _m_pDialogs->m_moraleBonusDlg.wasModified() || _m_pDialogs->m_luckBonusDlg.wasModified()
           || _m_pDialogs->m_resourcesDlg.wasModified() || _m_pDialogs->m_primarySkillBonusesDlg.wasModified()
           || _m_pDialogs->m_secondarySkillsDlg.wasModified() || _m_pDialogs->m_artifactsDlg.wasModified()
           || _m_pDialogs->m_spellsDlg.wasModified() || _m_pDialogs->m_creaturesDlg.wasModified();
}

void TBlackBoxPropsContentsPage::DoDataExchange(CDataExchange* pDX)
{
    DDX_Control(pDX, IDC_CATEGORY_COMBO, _m_categoryCombo);
}

BEGIN_MESSAGE_MAP(TBlackBoxPropsContentsPage, CPropertyPage)
    ON_CBN_SELCHANGE(IDC_CATEGORY_COMBO, OnSelChangeCategoryCombo)
    ON_WM_CREATE()
    ON_WM_DESTROY()
END_MESSAGE_MAP()

int TBlackBoxPropsContentsPage::OnCreate(LPCREATESTRUCT lpCreateStruct)
{
    if (CPropertyPage::OnCreate(lpCreateStruct) == -1
        || !_m_pDialogs->m_experienceBonusDlg.Create(TExperienceBonusDlg::IDD, this)
        || !_m_pDialogs->m_manaBonusDlg.Create(TManaBonusDlg::IDD, this)
        || !_m_pDialogs->m_moraleBonusDlg.Create(TMoraleBonusDlg::IDD, this)
        || !_m_pDialogs->m_luckBonusDlg.Create(TLuckBonusDlg::IDD, this)
        || !_m_pDialogs->m_resourcesDlg.Create(TResourcesDlg::IDD, this)
        || !_m_pDialogs->m_primarySkillBonusesDlg.Create(TPrimarySkillBonusesDlg::IDD, this)
        || !_m_pDialogs->m_secondarySkillsDlg.Create(TSecondarySkillsDlg::IDD, this)
        || !_m_pDialogs->m_artifactsDlg.Create(TArtifactsDlg::IDD, this)
        || !_m_pDialogs->m_spellsDlg.Create(TSpellsDlg::IDD, this)
        || !_m_pDialogs->m_creaturesDlg.Create(TCreaturesDlg::IDD, this))
        return -1;
    return 0;
}

void TBlackBoxPropsContentsPage::OnDestroy()
{
    _m_pDialogs->m_creaturesDlg.DestroyWindow();
    _m_pDialogs->m_spellsDlg.DestroyWindow();
    _m_pDialogs->m_artifactsDlg.DestroyWindow();
    _m_pDialogs->m_secondarySkillsDlg.DestroyWindow();
    _m_pDialogs->m_primarySkillBonusesDlg.DestroyWindow();
    _m_pDialogs->m_resourcesDlg.DestroyWindow();
    _m_pDialogs->m_luckBonusDlg.DestroyWindow();
    _m_pDialogs->m_moraleBonusDlg.DestroyWindow();
    _m_pDialogs->m_manaBonusDlg.DestroyWindow();
    _m_pDialogs->m_experienceBonusDlg.DestroyWindow();
    CPropertyPage::OnDestroy();
}

inline CString getCategoryName(unsigned int category);

// Fill the category combo, move every category's dialog to the frame's
// top-left corner, after the frame and each other in the tab order, then
// destroy the frame and show the first category.
//
//     +------------------------------------------+
//     | Category    [Experience           v]     |
//     | ---------------------------------------- |
//     | +--------------------------------------+ |
//     | | IDC_FRAME: the ten category dialogs  | |
//     | | lie here, one of them shown          | |
//     | +--------------------------------------+ |
//     +------------------------------------------+
BOOL TBlackBoxPropsContentsPage::OnInitDialog()
{
    GetDlgItem(IDC_CATEGORY_STATIC)->SetWindowText(SBlackBoxPropsContentsPageText::kCategoryStaticStr);
    _m_category = 0;
    CPropertyPage::OnInitDialog();
    CWnd* pFrame = GetDlgItem(IDC_FRAME);
    CRect rect;
    pFrame->GetWindowRect(&rect);
    ScreenToClient(&rect);
    CWnd* pInsertAfter = pFrame;
    int index;
    for (unsigned int category = 0; category < s_kNumCategories; category++) {
        index = _m_categoryCombo.AddString(getCategoryName(category));
        _m_categoryCombo.SetItemData(index, category);
        _m_apCategoryDlg[category]->SetWindowPos(pInsertAfter, rect.left, rect.top, 0, 0, SWP_NOSIZE);
        pInsertAfter = _m_apCategoryDlg[category];
    }
    pFrame->DestroyWindow();
    index = 0;
    while (_m_categoryCombo.GetItemData(index) != _m_category)
        index++;
    _m_categoryCombo.SetCurSel(index);
    _m_apCategoryDlg[_m_category]->ShowWindow(SW_SHOW);
    return TRUE;
}

// A category's name in the combo.
inline CString getCategoryName(unsigned int category)
{
    static const char* const akCategoryNames[TBlackBoxPropsContentsPage::s_kNumCategories] = {
        kExperienceStr,
        kManaStr,
        kMoraleStr,
        kLuckStr,
        kResourcesStr,
        kPrimarySkillsStr,
        kSecondarySkillsStr,
        kArtifactsStr,
        kSpellsStr,
        kCreaturesStr
    };
    return CString(akCategoryNames[category]);
}

// OK reaches every category's dialog, shown or not.
void TBlackBoxPropsContentsPage::OnOK()
{
    CPropertyPage::OnOK();
    _m_pDialogs->m_experienceBonusDlg.OnOK();
    _m_pDialogs->m_manaBonusDlg.OnOK();
    _m_pDialogs->m_moraleBonusDlg.OnOK();
    _m_pDialogs->m_luckBonusDlg.OnOK();
    _m_pDialogs->m_resourcesDlg.OnOK();
    _m_pDialogs->m_primarySkillBonusesDlg.OnOK();
    _m_pDialogs->m_secondarySkillsDlg.OnOK();
    _m_pDialogs->m_artifactsDlg.OnOK();
    _m_pDialogs->m_spellsDlg.OnOK();
    _m_pDialogs->m_creaturesDlg.OnOK();
}

void TBlackBoxPropsContentsPage::OnSelChangeCategoryCombo()
{
    _m_apCategoryDlg[_m_category]->ShowWindow(SW_HIDE);
    _m_category = _m_categoryCombo.GetItemData(_m_categoryCombo.GetCurSel());
    _m_apCategoryDlg[_m_category]->ShowWindow(SW_SHOW);
}
