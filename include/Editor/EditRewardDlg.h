// The reward editor a Seer's Hut's properties dialog opens: one radio per
// reward kind, none first, and the kind's page over the dialog's frame.
// The pages are panels of their own; OK takes the shown page's reward. The
// dialog visits the reward it opens with to fill and show that kind's page.
//
//     +------------------------------------------------+
//     | Select the reward type                         |
//     | ( ) None         ( ) Luck          ( ) Artifact |
//     | ( ) Experience   ( ) Resource      ( ) Spell    |
//     | ( ) Mana         ( ) Primary skill ( ) Creatures|
//     | ( ) Morale       ( ) Secondary skill            |
//     | ---------------------------------------------- |
//     | +--------------------------------------------+ |
//     | | IDC_FRAME: the checked kind's page         | |
//     | +--------------------------------------------+ |
//     | ---------------------------------------------- |
//     |           [  OK  ] [Cancel] [ Help ]           |
//     +------------------------------------------------+
#ifndef HOMM3_EDITOR_EDITREWARDDLG_H
#define HOMM3_EDITOR_EDITREWARDDLG_H

#include <memory>

#include "fixed_ints.h"
#include "gameversion.h"
#include "Dialogs/Dialog.h"
#include "Editor/SeersHut.h"
#include "Editor/resource.h"

class TEditRewardDlg : public dialogs::Dialog, private TSeersHut::TReward::TVisitor {
public:
    enum { s_kNumRewardTypes = kNumRewardTypes };

    TEditRewardDlg(const TSeersHut::TReward* pReward, EGameVersion mapVersion);
    ~TEditRewardDlg() override;

    // The reward OK left, none for the first radio; the dialog lets go of
    // it.
    std::auto_ptr<TSeersHut::TReward> getReward();

    enum { IDD = IDD_EDIT_REWARD };

protected:
    void onInit() override;
    void onOK() override;
    void OnRewardTypeRadio();

private:
    struct _TPages;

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

    void _showPage(i32 rewardType);

    i32 _m_rewardType;
    std::auto_ptr<TSeersHut::TReward> _m_pReward;
    std::unique_ptr<_TPages> _m_pPages;
};

#endif
