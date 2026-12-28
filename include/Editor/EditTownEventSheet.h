// The town event property sheet: the timed event sheet's general and
// resources pages plus the buildings and creatures pages, over a copy of
// the event that run() updates from the pages that changed.
#ifndef HOMM3_EDITOR_EDITTOWNEVENTSHEET_H
#define HOMM3_EDITOR_EDITTOWNEVENTSHEET_H

#include "fixed_ints.h"
#include "gameversion.h"
#include "Dialogs/Dialog.h"
#include "Editor/EditTimedEventGeneralPage.h"
#include "Editor/EditTimedEventResourcesPage.h"
#include "Editor/EditTownEventBuildingsPage.h"
#include "Editor/EditTownEventCreaturesPage.h"
#include "Editor/Player.h"
#include "Editor/Town.h"

class TEditTownEventSheet : public dialogs::Sheet, private TEditTimedEventGeneralPageParentSheet {
public:
    TEditTownEventSheet(const TPlayerMask& playersPresent, TTownType townType, EGameVersion mapVersion,
                        const TTown::TTimedEvent& event);

    i32 run() override;

    TTown::TTimedEvent getEvent() const { return _m_event; }

    // The general page's name turned blank or not blank.
    void onEnableOK() override;
    void onDisableOK() override;

private:
    TTown::TTimedEvent _m_event;
    TEditTimedEventGeneralPage _m_generalPage;
    TEditTimedEventResourcesPage _m_resourcesPage;
    TEditTownEventBuildingsPage _m_buildingsPage;
    TEditTownEventCreaturesPage _m_creaturesPage;
};

#endif
