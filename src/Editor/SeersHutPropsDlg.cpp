// The Seer's Hut's properties dialog: the quest location dialog with the
// hut's reward, described by a visitor of the reward.
#include "Editor/stdafx.h"
#include "Editor/common.h"
#include "terrain.h"

#include "artifact.h"
#include "exceptions.h"
#include "va.h"
#include "Editor/EditRewardDlg.h"
#include "Editor/GameMap.h"
#include "Editor/GameResource.h"
#include "Editor/Hero.h"
#include "Editor/MapEditorText.h"
#include "Editor/Monster.h"
#include "Editor/SeersHutPropsDlg.h"

// The hut's default messages: seerhut.txt's second column.
enum { kSeersHutTextColumn = 1 };

namespace {
// One line of the description: what the reward gives.
class TGetRewardDescFunc : private TSeersHut::TReward::TVisitor {
public:
    CString operator()(const TSeersHut::TReward* pReward);

    virtual void visit(const TSeersHut::TRewardExperience& reward);
    virtual void visit(const TSeersHut::TRewardMana& reward);
    virtual void visit(const TSeersHut::TRewardMorale& reward);
    virtual void visit(const TSeersHut::TRewardLuck& reward);
    virtual void visit(const TSeersHut::TRewardResource& reward);
    virtual void visit(const TSeersHut::TRewardPrimarySkill& reward);
    virtual void visit(const TSeersHut::TRewardSecondarySkill& reward);
    virtual void visit(const TSeersHut::TRewardArtifact& reward);
    virtual void visit(const TSeersHut::TRewardSpell& reward);
    virtual void visit(const TSeersHut::TRewardCreature& reward);

private:
    CString _m_desc;
};
}

CString TGetRewardDescFunc::operator()(const TSeersHut::TReward* pReward)
{
    if (pReward != NULL)
        pReward->accept(this);
    else
        _m_desc = kNoRewardStr;
    CString desc(_m_desc);
    _m_desc = "";
    return desc;
}

void TGetRewardDescFunc::visit(const TSeersHut::TRewardExperience& reward)
{
    _m_desc.Format(kRewardExperienceFmtStr, reward.getBonus());
}

void TGetRewardDescFunc::visit(const TSeersHut::TRewardMana& reward)
{
    _m_desc.Format(kRewardManaFmtStr, reward.getBonus());
}

void TGetRewardDescFunc::visit(const TSeersHut::TRewardMorale& reward)
{
    _m_desc.Format(kRewardMoraleFmtStr, reward.getBonus());
}

void TGetRewardDescFunc::visit(const TSeersHut::TRewardLuck& reward)
{
    _m_desc.Format(kRewardLuckFmtStr, reward.getBonus());
}

void TGetRewardDescFunc::visit(const TSeersHut::TRewardResource& reward)
{
    _m_desc.Format("%d %s", reward.getQuantity(), akGameResourceTypeTraits[reward.getType()].m_name);
}

void TGetRewardDescFunc::visit(const TSeersHut::TRewardPrimarySkill& reward)
{
    _m_desc.Format("+%d %s", reward.getBonus(), THero::s_akPrimarySkillTraits[reward.getSkill()].m_name);
}

void TGetRewardDescFunc::visit(const TSeersHut::TRewardSecondarySkill& reward)
{
    _m_desc.Format("%s %s", THero::s_akSkillMasteryTraits[reward.getMastery() - eMasteryBasic].m_name,
                   THero::s_akSecondarySkillTraits[reward.getSkill()].m_name);
}

void TGetRewardDescFunc::visit(const TSeersHut::TRewardArtifact& reward)
{
    _m_desc = akArtifactTraits[reward.getArtifact()].m_name;
}

void TGetRewardDescFunc::visit(const TSeersHut::TRewardSpell& reward)
{
    _m_desc.Format(kRewardSpellFmtStr, akSpellTraits[reward.getSpell()].m_name);
}

void TGetRewardDescFunc::visit(const TSeersHut::TRewardCreature& reward)
{
    const TCreatureStack& creatureStack = reward.getCreatureStack();
    TCreatureType type = creatureStack.getCreatureType();
    unsigned int quantity = creatureStack.getQuantity();
    _m_desc.Format("%d %s", quantity, GetArmyName(type, quantity));
}

TSeersHutPropsDlg::TSeersHutPropsDlg(CWnd* pParent, TGameMap* pMap, bool bSecondLayer, unsigned int objID)
    : TQuestLocationPropsDlg(TSeersHutPropsDlg::IDD, pParent, pMap, bSecondLayer, objID, kSeersHutTextColumn),
      _m_pMap(pMap),
      _m_bSecondLayer(bSecondLayer),
      _m_objID(objID),
      _m_pOldHut(_getOldHut()),
      _m_pNewHut(NULL),
      _m_bModified(false)
{
    _m_pNewMap = std::auto_ptr<TGameMap>(new TGameMap(*_m_pMap));
    if (!_m_pNewMap.get())
        throw TAllocationFailure();
    _setNewMap(_m_pNewMap.get());
    _m_pNewHut = dynamic_cast<TSeersHut*>(_m_pNewMap->getPLayer(_m_bSecondLayer)->getPObject(_m_objID));
}

TSeersHutPropsDlg::~TSeersHutPropsDlg()
{
}

const TSeersHut* TSeersHutPropsDlg::_getOldHut() const
{
    const TGameMap* pMap = _m_pMap;
    return dynamic_cast<const TSeersHut*>(pMap->getLayer(_m_bSecondLayer).getPObject(_m_objID));
}

// Removing the quest drops the reward and disables its controls; a quest
// enables them.
void TSeersHutPropsDlg::_onQuestChanged(const TQuest* pNewQuest)
{
    TQuestLocationPropsDlg::_onQuestChanged(pNewQuest);
    if (pNewQuest == NULL) {
        if (_m_pReward.get() != NULL) {
            _m_pReward = std::auto_ptr<TSeersHut::TReward>();
            TGetRewardDescFunc getRewardDesc;
            _m_rewardStatic.SetWindowText(getRewardDesc(NULL));
        }
        _m_rewardStatic.EnableWindow(FALSE);
        _m_editRewardButton.EnableWindow(FALSE);
    } else {
        _m_rewardStatic.EnableWindow(TRUE);
        _m_editRewardButton.EnableWindow(TRUE);
    }
}

void TSeersHutPropsDlg::DoDataExchange(CDataExchange* pDX)
{
    TQuestLocationPropsDlg::DoDataExchange(pDX);
    DDX_Control(pDX, IDC_QUEST_REWARD_STATIC, _m_rewardStatic);
    DDX_Control(pDX, IDC_EDIT_REWARD_BUTTON, _m_editRewardButton);
}

BEGIN_MESSAGE_MAP(TSeersHutPropsDlg, TQuestLocationPropsDlg)
    ON_BN_CLICKED(IDC_EDIT_REWARD_BUTTON, OnEditRewardButton)
END_MESSAGE_MAP()

int TSeersHutPropsDlg::DoModal()
{
    int result = CDialog::DoModal();
    if (result == IDOK && _m_bModified)
        *_m_pMap = *_m_pNewMap;
    return result;
}

// Copy the hut's reward and describe it; a hut without a quest disables the
// reward's controls.
BOOL TSeersHutPropsDlg::OnInitDialog()
{
    GetDlgItem(IDC_QUEST_REWARD_GROUP)->SetWindowText(SSeersHutPropsDlgText::kRewardStaticStr);
    GetDlgItem(IDC_EDIT_REWARD_BUTTON)->SetWindowText(SSeersHutPropsDlgText::kEditRewardButtonStr);
    _m_bModified = false;
    if (_m_pNewHut->getPQuestReward() != NULL) {
        _m_pReward = _m_pNewHut->getPQuestReward()->clone();
        if (!_m_pReward.get())
            throw TAllocationFailure();
    }
    TQuestLocationPropsDlg::OnInitDialog();
    TGetRewardDescFunc getRewardDesc;
    _m_rewardStatic.SetWindowText(getRewardDesc(_m_pReward.get()));
    if (_m_pNewHut->getPQuest() == NULL) {
        _m_rewardStatic.EnableWindow(FALSE);
        _m_editRewardButton.EnableWindow(FALSE);
    }
    return TRUE;
}

// Store the quest location, then the reward of a hut with a quest. The
// dialog is modified when the quest location changed or the hut gained,
// lost or changed its reward.
void TSeersHutPropsDlg::OnOK()
{
    TQuestLocationPropsDlg::OnOK();
    if (_m_pNewHut->getPQuest() != NULL) {
        if (_m_pReward.get() != NULL)
            _m_pNewHut->setReward(_m_pReward);
        else if (_m_pNewHut->getPQuestReward() != NULL)
            _m_pNewHut->clearReward();
    }
    _m_bModified = _m_bModified || TQuestLocationPropsDlg::wasModified()
                   || (_m_pNewHut->getPQuestReward() != NULL) != (_m_pOldHut->getPQuestReward() != NULL)
                   || (_m_pNewHut->getPQuestReward() != NULL
                       && !TSeersHut::TReward::equivalent(*_m_pNewHut->getPQuestReward(), *_m_pOldHut->getPQuestReward()));
}

void TSeersHutPropsDlg::OnEditRewardButton()
{
    TEditRewardDlg dlg(this, _m_pReward.get(), _m_pNewMap->getVersion());
    if (dlg.DoModal() == IDOK) {
        _m_pReward = dlg.getReward();
        TGetRewardDescFunc getRewardDesc;
        _m_rewardStatic.SetWindowText(getRewardDesc(_m_pReward.get()));
    }
}
