// The timed event property sheet: the general and resources pages over a
// copy of the event, which run() updates from the pages that changed.
// The sheet is the general page's parent: a blank name disables OK.
#ifndef HOMM3_EDITOR_EDITTIMEDEVENTSHEET_H
#define HOMM3_EDITOR_EDITTIMEDEVENTSHEET_H

#include "fixed_ints.h"
#include "gameversion.h"
#include "Dialogs/Dialog.h"
#include "Editor/EditTimedEventGeneralPage.h"
#include "Editor/EditTimedEventResourcesPage.h"
#include "Editor/Player.h"
#include "Editor/TimedEvent.h"

class TEditTimedEventSheet : public dialogs::Sheet, private TEditTimedEventGeneralPageParentSheet {
public:
    TEditTimedEventSheet(const TPlayerMask& playersPresent, EGameVersion mapVersion, const TTimedEvent& event);

    i32 run() override;

    TTimedEvent getEvent() const { return _m_event; }

    // The general page's name turned blank or not blank.
    void onEnableOK() override;
    void onDisableOK() override;

private:
    TTimedEvent _m_event;
    TEditTimedEventGeneralPage _m_generalPage;
    TEditTimedEventResourcesPage _m_resourcesPage;
};

#endif
