// The creatures page of the town event sheet: a growth bonus edit and spin
// for each of the town's seven creature generators, labelled with the
// generator's creatures.
#ifndef HOMM3_EDITOR_EDITTOWNEVENTCREATURESPAGE_H
#define HOMM3_EDITOR_EDITTOWNEVENTCREATURESPAGE_H

#include "Dialogs/Dialog.h"
#include "Editor/resource.h"
#include "Editor/Town.h"

class TEditTownEventCreaturesPage : public dialogs::Page {
public:
    TEditTownEventCreaturesPage(const TTown::TTimedEvent& event, TTownType townType);

    const TTown::TGeneratorBonuses& getGeneratorBonuses() const { return _m_generatorBonuses; }
    bool wasModified() const { return _m_bModified; }

    enum { IDD = IDD_EDIT_TOWN_EVENT_CREATURES };

    void onInit() override;
    void onOK() override;

private:
    struct _TGeneratorControls {
        dialogs::Text* m_pNameStatic;
        dialogs::Edit* m_pBonusEdit;
        dialogs::Spin* m_pBonusSpin;
    };

    const TTown::TTimedEvent& _m_event;
    TTownType _m_townType;
    bool _m_bModified;
    TTown::TGeneratorBonuses _m_generatorBonuses;
    _TGeneratorControls _m_aGeneratorControls[TTown::s_kNumGeneratorTypes];
};

#endif
