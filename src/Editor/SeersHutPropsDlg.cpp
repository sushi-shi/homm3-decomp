// The Seer's Hut's properties dialog: the quest location dialog with the
// hut's reward, described by a visitor of the reward.
#include "Editor/common.h"

#include "artifact.h"
#include "questtype.h"
#include "Editor/EditRewardDlg.h"
#include "Editor/FormattedStdString.h"
#include "Editor/GameMap.h"
#include "Editor/GameResource.h"
#include "Editor/Hero.h"
#include "Editor/MapEditorText.h"
#include "Editor/Monster.h"
#include "Editor/SeersHutPropsDlg.h"

namespace {
// One line of the description: what the reward gives.
class TGetRewardDescFunc : private TSeersHut::TReward::TVisitor {
public:
    std::string operator()(const TSeersHut::TReward* pReward);

    void visit(const TSeersHut::TRewardExperience& reward) override;
    void visit(const TSeersHut::TRewardMana& reward) override;
    void visit(const TSeersHut::TRewardMorale& reward) override;
    void visit(const TSeersHut::TRewardLuck& reward) override;
    void visit(const TSeersHut::TRewardResource& reward) override;
    void visit(const TSeersHut::TRewardPrimarySkill& reward) override;
    void visit(const TSeersHut::TRewardSecondarySkill& reward) override;
    void visit(const TSeersHut::TRewardArtifact& reward) override;
    void visit(const TSeersHut::TRewardSpell& reward) override;
    void visit(const TSeersHut::TRewardCreature& reward) override;

private:
    std::string _m_desc;
};
}

std::string TGetRewardDescFunc::operator()(const TSeersHut::TReward* pReward)
{
    if (pReward != NULL)
        pReward->accept(this);
    else
        _m_desc = kNoRewardStr;
    return _m_desc;
}

void TGetRewardDescFunc::visit(const TSeersHut::TRewardExperience& reward)
{
    _m_desc = TFormattedStdString(kRewardExperienceFmtStr, reward.getBonus());
}

void TGetRewardDescFunc::visit(const TSeersHut::TRewardMana& reward)
{
    _m_desc = TFormattedStdString(kRewardManaFmtStr, reward.getBonus());
}

void TGetRewardDescFunc::visit(const TSeersHut::TRewardMorale& reward)
{
    _m_desc = TFormattedStdString(kRewardMoraleFmtStr, reward.getBonus());
}

void TGetRewardDescFunc::visit(const TSeersHut::TRewardLuck& reward)
{
    _m_desc = TFormattedStdString(kRewardLuckFmtStr, reward.getBonus());
}

void TGetRewardDescFunc::visit(const TSeersHut::TRewardResource& reward)
{
    _m_desc = TFormattedStdString("%d %s", reward.getQuantity(), akGameResourceTypeTraits[reward.getType()].m_name);
}

void TGetRewardDescFunc::visit(const TSeersHut::TRewardPrimarySkill& reward)
{
    _m_desc = TFormattedStdString("+%d %s", reward.getBonus(), THero::s_akPrimarySkillTraits[reward.getSkill()].m_name);
}

void TGetRewardDescFunc::visit(const TSeersHut::TRewardSecondarySkill& reward)
{
    _m_desc = TFormattedStdString("%s %s", THero::s_akSkillMasteryTraits[reward.getMastery() - eMasteryBasic].m_name,
                                  THero::s_akSecondarySkillTraits[reward.getSkill()].m_name);
}

void TGetRewardDescFunc::visit(const TSeersHut::TRewardArtifact& reward)
{
    _m_desc = akArtifactTraits[reward.getArtifact()].m_name;
}

void TGetRewardDescFunc::visit(const TSeersHut::TRewardSpell& reward)
{
    _m_desc = TFormattedStdString(kRewardSpellFmtStr, akSpellTraits[reward.getSpell()].m_name);
}

void TGetRewardDescFunc::visit(const TSeersHut::TRewardCreature& reward)
{
    const TCreatureStack& creatureStack = reward.getCreatureStack();
    TCreatureType type = creatureStack.getCreatureType();
    u32 quantity = creatureStack.getQuantity();
    _m_desc = TFormattedStdString("%d %s", quantity, GetArmyName(type, quantity));
}

TSeersHutPropsDlg::TSeersHutPropsDlg(TGameMap* pMap, bool bSecondLayer, u32 objID)
    : TQuestLocationPropsDlg(TSeersHutPropsDlg::IDD, pMap, bSecondLayer, objID, kSeersHutTextColumn),
      _m_pMap(pMap),
      _m_bSecondLayer(bSecondLayer),
      _m_objID(objID),
      _m_pOldHut(_getOldHut()),
      _m_pNewMap(std::make_unique<TGameMap>(*pMap)),
      _m_pNewHut(NULL),
      _m_bModified(false)
{
    _setNewMap(_m_pNewMap.get());
    _m_pNewHut = dynamic_cast<TSeersHut*>(_m_pNewMap->getPLayer(_m_bSecondLayer)->getPObject(_m_objID));
    onClick(IDC_EDIT_REWARD_BUTTON, &TSeersHutPropsDlg::OnEditRewardButton);
}

TSeersHutPropsDlg::~TSeersHutPropsDlg() = default;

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
            _m_rewardStatic.setText(TGetRewardDescFunc()(NULL));
        }
        _m_rewardStatic.enable(false);
        _m_editRewardButton.enable(false);
    } else {
        _m_rewardStatic.enable();
        _m_editRewardButton.enable();
    }
}

i32 TSeersHutPropsDlg::run()
{
    i32 result = TQuestLocationPropsDlg::run();
    if (result == IDOK && _m_bModified)
        *_m_pMap = *_m_pNewMap;
    return result;
}

// Copy the hut's reward and describe it; a hut without a quest disables the
// reward's controls.
void TSeersHutPropsDlg::onInit()
{
    control(IDC_QUEST_REWARD_GROUP).setText(SSeersHutPropsDlgText::kRewardStaticStr);
    control(IDC_EDIT_REWARD_BUTTON).setText(SSeersHutPropsDlgText::kEditRewardButtonStr);
    _m_bModified = false;
    if (_m_pNewHut->getPQuestReward() != NULL)
        _m_pReward = _m_pNewHut->getPQuestReward()->clone();
    TQuestLocationPropsDlg::onInit();
    _m_rewardStatic.setText(TGetRewardDescFunc()(_m_pReward.get()));
    if (_m_pNewHut->getPQuest() == NULL) {
        _m_rewardStatic.enable(false);
        _m_editRewardButton.enable(false);
    }
}

// Store the quest location, then the reward of a hut with a quest. The
// dialog is modified when the quest location changed or the hut gained,
// lost or changed its reward.
void TSeersHutPropsDlg::onOK()
{
    TQuestLocationPropsDlg::onOK();
    if (_m_pNewHut->getPQuest() != NULL) {
        if (_m_pReward.get() != NULL)
            _m_pNewHut->setReward(_m_pReward);
        else if (_m_pNewHut->getPQuestReward() != NULL)
            _m_pNewHut->clearReward();
    }
    _m_bModified = _m_bModified || TQuestLocationPropsDlg::wasModified()
                   || (_m_pNewHut->getPQuestReward() != NULL) != (_m_pOldHut->getPQuestReward() != NULL)
                   || (_m_pNewHut->getPQuestReward() != NULL
                       && !TSeersHut::TReward::equivalent(*_m_pNewHut->getPQuestReward(),
                                                          *_m_pOldHut->getPQuestReward()));
}

void TSeersHutPropsDlg::OnEditRewardButton()
{
    TEditRewardDlg dlg(_m_pReward.get(), _m_pNewMap->getVersion());
    if (dlg.run() == IDOK) {
        _m_pReward = dlg.getReward();
        _m_rewardStatic.setText(TGetRewardDescFunc()(_m_pReward.get()));
    }
}
