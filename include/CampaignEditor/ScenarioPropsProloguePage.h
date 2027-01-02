// The prologue and epilogue pages of the scenario properties sheet:
// whether the scenario has one, its movie (with a preview), its music and
// its text. One dialog template serves both; each page reads and writes its
// own part of the scenario.
#ifndef HOMM3_CAMPAIGN_EDITOR_SCENARIOPROPSPROLOGUEPAGE_H
#define HOMM3_CAMPAIGN_EDITOR_SCENARIOPROPSPROLOGUEPAGE_H

#include <memory>
#include "Platform/Utf8.h"

#include "fixed_ints.h"
#include "CampaignEditor/Campaign.h"
#include "CampaignEditor/resource.h"
#include "Dialogs/Dialog.h"

class TScenarioPropsProloguePageBase : public dialogs::Page {
public:
    TScenarioPropsProloguePageBase(const TScenario& oldScenario, TScenario& newScenario, i32 campaignVersion,
                                   const utf8::Text& caption);

    bool wasModified() const { return _m_bModified; }
    // Follows the scenario's map: no map, nothing to edit.
    void update();

    enum { IDD = IDD_SCENARIO_PROPS_PROLOGUE };
    dialogs::Edit& _m_messageEdit = get<dialogs::Edit>(IDC_MESSAGE_EDIT);
    dialogs::List& _m_musicList = get<dialogs::List>(IDC_MUSIC_LIST);
    dialogs::Combo& _m_movieCombo = get<dialogs::Combo>(IDC_MOVIE_COMBO);
    dialogs::Picture& _m_previewStatic = get<dialogs::Picture>(IDC_PREVIEW_STATIC);
    dialogs::Button& _m_hasPrologueCheck = get<dialogs::Button>(IDC_HAS_PROLOGUE_CHECK);

    void onInit() override;
    void onOK() override;

protected:
    void OnHasPrologueCheck();
    void OnSelChangeMovieCombo();
    void onEnable(bool bEnable) override;

    virtual utf8::Text getCheckText() const = 0;
    virtual const TScenarioPrologue* getPrologue(const TScenario& scenario) const = 0;
    virtual void setPrologue(TScenario& scenario, std::auto_ptr<TScenarioPrologue> pPrologue) const = 0;
    virtual void removePrologue(TScenario& scenario) const = 0;

private:
    void _showPrologue(const TScenarioPrologue* pPrologue);
    void _getPrologue(std::auto_ptr<TScenarioPrologue>& pPrologue);

    const TScenario& _m_oldScenario;
    TScenario& _m_newScenario;
    i32 _m_campaignVersion;
    bool _m_bModified;
    bool _m_bInitialized;
};

class TScenarioPropsProloguePage : public TScenarioPropsProloguePageBase {
public:
    TScenarioPropsProloguePage(const TScenario& oldScenario, TScenario& newScenario, i32 campaignVersion);

protected:
    utf8::Text getCheckText() const override;
    const TScenarioPrologue* getPrologue(const TScenario& scenario) const override;
    void setPrologue(TScenario& scenario, std::auto_ptr<TScenarioPrologue> pPrologue) const override;
    void removePrologue(TScenario& scenario) const override;
};

class TScenarioPropsEpiloguePage : public TScenarioPropsProloguePageBase {
public:
    TScenarioPropsEpiloguePage(const TScenario& oldScenario, TScenario& newScenario, i32 campaignVersion);

protected:
    utf8::Text getCheckText() const override;
    const TScenarioPrologue* getPrologue(const TScenario& scenario) const override;
    void setPrologue(TScenario& scenario, std::auto_ptr<TScenarioPrologue> pPrologue) const override;
    void removePrologue(TScenario& scenario) const override;
};

#endif
