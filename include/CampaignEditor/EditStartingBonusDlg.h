// The dialog that edits one bonus of a scenario's bonus starting option. A
// radio per bonus type selects which of the eight panels, one per
// TScenarioBonusType, shows in the frame; OK takes that panel's bonus. The
// dialog visits the bonus it starts with to select its type.
//
//     +-----------------------------------+
//     | (o) Spell        ( ) Spell scroll |
//     | ( ) Creature     ...              |
//     | --------------------------------- |
//     | +-------------------------------+ |
//     | | one of the eight panels       | |
//     | +-------------------------------+ |
//     |          [  OK  ] [Cancel]        |
//     +-----------------------------------+
#ifndef HOMM3_CAMPAIGN_EDITOR_EDITSTARTINGBONUSDLG_H
#define HOMM3_CAMPAIGN_EDITOR_EDITSTARTINGBONUSDLG_H

#include <memory>

#include "fixed_ints.h"
#include "CampaignEditor/Campaign.h"
#include "CampaignEditor/resource.h"
#include "Dialogs/Dialog.h"

// One bonus type's controls: a panel of the bonus dialog that builds a bonus
// of its type and tells its client whether its choice makes one.
class TStartingBonusTypeDlg : public dialogs::Dialog {
public:
    class TClient {
    public:
        virtual void onBValidChange(TStartingBonusTypeDlg* pDlg, bool bValid) = 0;
    };

    TStartingBonusTypeDlg(i32 id, TClient* pClient, bool bValid);

    // Whether the scenario's player can take a bonus of the type.
    virtual bool isAvailable() const { return true; }
    virtual std::auto_ptr<TScenarioStartingBonus> getBonus() const = 0;

    bool getBValid() const { return _m_bValid; }

protected:
    void setBValid(bool bValid);

private:
    TClient* _m_pClient;
    bool _m_bValid;
};

class TEditStartingBonusDlg : public dialogs::Dialog,
                              private TScenarioStartingBonus::TVisitor,
                              private TStartingBonusTypeDlg::TClient {
public:
    // The bonus to edit (a new one when NULL) for the player of the
    // scenario's map, in the campaign's version.
    TEditStartingBonusDlg(const TCampaignScenarioMap* pMap, i32 player, i32 campaignVersion,
                          const TScenarioStartingBonus* pBonus);
    ~TEditStartingBonusDlg() override;

    // Hands the bonus over.
    std::auto_ptr<TScenarioStartingBonus> releaseBonus();

    enum { IDD = IDD_EDIT_STARTING_BONUS };
    dialogs::Button& _m_okButton = get<dialogs::Button>(IDOK);
    i32 _m_type;

protected:
    void onInit() override;
    void onOK() override;
    void OnTypeRadio();

private:
    struct _TTypeDlgs;

    void visit(const TScenarioBonusSpell& bonus) override;
    void visit(const TScenarioBonusCreature& bonus) override;
    void visit(const TScenarioBonusBuilding& bonus) override;
    void visit(const TScenarioBonusArtifact& bonus) override;
    void visit(const TScenarioBonusSpellScroll& bonus) override;
    void visit(const TScenarioBonusPrimarySkill& bonus) override;
    void visit(const TScenarioBonusSecondarySkill& bonus) override;
    void visit(const TScenarioBonusResource& bonus) override;

    void onBValidChange(TStartingBonusTypeDlg* pDlg, bool bValid) override;

    void _setType(i32 type);

    std::auto_ptr<TScenarioStartingBonus> _m_pBonus;
    std::unique_ptr<_TTypeDlgs> _m_pTypeDlgs;
    // Until onInit has shown the bonus: the panels' validity then leaves OK
    // alone.
    bool _m_bInactive;
};

#endif
