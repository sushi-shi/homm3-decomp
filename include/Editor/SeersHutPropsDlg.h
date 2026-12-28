// The Seer's Hut's properties dialog: the quest location dialog over a copy
// of the map with the hut's reward, its description and the reward editor's
// button; the reward needs a quest. run() assigns the copy back when OK
// changed the quest location or the reward. The hut's default messages are
// seerhut.txt's second column.
#ifndef HOMM3_EDITOR_SEERSHUTPROPSDLG_H
#define HOMM3_EDITOR_SEERSHUTPROPSDLG_H

#include <memory>

#include "fixed_ints.h"
#include "Editor/QuestLocationPropsDlg.h"
#include "Editor/SeersHut.h"
#include "Editor/resource.h"

class TGameMap;

class TSeersHutPropsDlg : public TQuestLocationPropsDlg {
public:
    TSeersHutPropsDlg(TGameMap* pMap, bool bSecondLayer, u32 objID);
    ~TSeersHutPropsDlg() override;

    i32 run() override;
    bool wasModified() const { return _m_bModified; }

    enum { IDD = IDD_SEERS_HUT_PROPS };

protected:
    void onInit() override;
    void onOK() override;
    void _onQuestChanged(const TQuest* pNewQuest) override;
    void OnEditRewardButton();

private:
    const TSeersHut* _getOldHut() const;

    TGameMap* _m_pMap;
    bool _m_bSecondLayer;
    u32 _m_objID;
    const TSeersHut* _m_pOldHut;
    std::unique_ptr<TGameMap> _m_pNewMap;
    TSeersHut* _m_pNewHut;
    std::auto_ptr<TSeersHut::TReward> _m_pReward;
    bool _m_bModified;
    dialogs::Text& _m_rewardStatic = get<dialogs::Text>(IDC_QUEST_REWARD_STATIC);
    dialogs::Button& _m_editRewardButton = get<dialogs::Button>(IDC_EDIT_REWARD_BUTTON);
};

#endif
