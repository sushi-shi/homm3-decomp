// The starting options page of the scenario properties sheet. A radio per
// option type (bonuses, a crossover from earlier scenarios, a starting
// hero) selects which of three panels shows in the frame and edits the
// scenario's options. The page visits the options it starts with to select
// their type.
//
//     +------------------------------+
//     | (o) Starting bonus options   |
//     | ( ) Hero crossover options   |
//     | ( ) Starting hero options    |
//     | ---------------------------- |
//     | +--------------------------+ |
//     | | one of the three panels  | |
//     | +--------------------------+ |
//     +------------------------------+
#ifndef HOMM3_CAMPAIGN_EDITOR_SCENARIOPROPSSTARTINGOPTIONSPAGE_H
#define HOMM3_CAMPAIGN_EDITOR_SCENARIOPROPSSTARTINGOPTIONSPAGE_H

#include <memory>

#include "fixed_ints.h"
#include "CampaignEditor/Campaign.h"
#include "CampaignEditor/resource.h"
#include "Dialogs/Dialog.h"

class TScenarioPropsStartingOptionsPage : public dialogs::Page, private TScenarioStartingOptions::TVisitor {
public:
    // The option types the radios offer, in dialog order: TScenarioOptionsType
    // less its none.
    enum {
        eTypeBonus,
        eTypeCrossoverScenario,
        eTypeStartingHero,
        kNumTypes
    };

    TScenarioPropsStartingOptionsPage(const TCampaign& oldCampaign, TCampaign& newCampaign, i32 scenario,
                                      i32 campaignVersion);
    ~TScenarioPropsStartingOptionsPage() override;

    bool wasModified() const { return _m_bModified; }
    // The page reads the scenario's map when it becomes active: nothing to
    // follow when the map changes.
    void update();

    enum { IDD = IDD_SCENARIO_PROPS_STARTING_OPTIONS };
    i32 _m_type;

    void onInit() override;
    void onOK() override;
    void onShow() override;
    void onHide() override;

protected:
    void OnTypeRadio();

private:
    struct _TTypeDlgs;

    void visit(const TScenarioOptionsBonus& options) override;
    void visit(const TScenarioOptionsCrossoverScenario& options) override;
    void visit(const TScenarioOptionsStartingHero& options) override;

    // The page's own controls, before the panels in the order of the Tab key.
    void _enableControls(bool bEnable);
    void _setType(i32 type);

    i32 _getScenarioIndex() const { return _m_scenario; }

    const TCampaign& _m_oldCampaign;
    TCampaign& _m_newCampaign;
    i32 _m_scenario;
    bool _m_bModified;
    std::unique_ptr<_TTypeDlgs> _m_pTypeDlgs;
};

#endif
