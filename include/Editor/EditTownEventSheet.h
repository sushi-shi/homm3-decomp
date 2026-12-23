// The town event property sheet: the timed event sheet's general and
// resources pages plus the buildings and creatures pages, over a copy of
// the event that DoModal updates from the pages that changed.
#ifndef HOMM3_EDITOR_EDITTOWNEVENTSHEET_H
#define HOMM3_EDITOR_EDITTOWNEVENTSHEET_H

#include <memory>

#include "fixed_ints.h"
#include "gameversion.h"
#include "Editor/EditTimedEventGeneralPage.h"
#include "Editor/EditTimedEventResourcesPage.h"
#include "Editor/EditTownEventBuildingsPage.h"
#include "Editor/EditTownEventCreaturesPage.h"
#include "Editor/Player.h"
#include "Editor/Town.h"

class TEditTownEventSheet : public CPropertySheet, private TEditTimedEventGeneralPageParentSheet {
public:
    TEditTownEventSheet(CWnd* pParentWnd, const TPlayerMask& playersPresent, TTownType townType,
                        EGameVersion mapVersion, const TTown::TTimedEvent& event);
    virtual ~TEditTownEventSheet();

    virtual i32 DoModal();

    TTown::TTimedEvent getEvent() const { return _m_event; }

    // The general page's name turned blank or not blank.
    virtual void onEnableOK();
    virtual void onDisableOK();

protected:
    DECLARE_MESSAGE_MAP()

private:
    TTown::TTimedEvent _m_event;
    std::auto_ptr<TEditTimedEventGeneralPage> _m_pGeneralPage;
    std::auto_ptr<TEditTimedEventResourcesPage> _m_pResourcesPage;
    std::auto_ptr<TEditTownEventBuildingsPage> _m_pBuildingsPage;
    std::auto_ptr<TEditTownEventCreaturesPage> _m_pCreaturesPage;
};

#endif
