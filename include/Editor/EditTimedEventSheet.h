// The timed event property sheet: the general and resources pages over a
// copy of the event, which DoModal updates from the pages that changed.
// The sheet is the general page's parent: a blank name disables OK.
//
// Evidence: Loki h3maped object 79. The parent interface is at 0x88, the
// event at 0x8c and the two pages' auto_ptrs at 0xd8 and 0xe0.
#ifndef HOMM3_EDITOR_EDITTIMEDEVENTSHEET_H
#define HOMM3_EDITOR_EDITTIMEDEVENTSHEET_H

#include <memory>

#include "gameversion.h"
#include "Editor/EditTimedEventGeneralPage.h"
#include "Editor/EditTimedEventResourcesPage.h"
#include "Editor/Player.h"
#include "Editor/TimedEvent.h"

// Evidence: RTTI gives the interface base as private (attributes 9).
class TEditTimedEventSheet : public CPropertySheet, private TEditTimedEventGeneralPageParentSheet {
public:
    TEditTimedEventSheet(CWnd* pParentWnd, const TPlayerMask& playersPresent, EGameVersion mapVersion,
                         const TTimedEvent& event);
    virtual ~TEditTimedEventSheet();

    virtual int DoModal();

    TTimedEvent getEvent() const { return _m_event; }

    // The general page's name turned blank or not blank.
    //
    // Evidence: The button is fetched into a local first, as the other
    // sheets do (HeroPrototypePropsSheet.cpp, TownPropsSheet.cpp). The
    // linker folds these bodies with TTownPropsSheet's (0x4c6bd7,
    // 0x4c6bee), which push the argument after the GetDlgItem call; the
    // chained call pushes it before.
    virtual void onEnableOK()
    {
        CWnd* pOKButton = GetDlgItem(IDOK);
        pOKButton->EnableWindow(TRUE);
    }
    virtual void onDisableOK()
    {
        CWnd* pOKButton = GetDlgItem(IDOK);
        pOKButton->EnableWindow(FALSE);
    }

protected:
    DECLARE_MESSAGE_MAP()

private:
    TTimedEvent _m_event;
    std::auto_ptr<TEditTimedEventGeneralPage> _m_pGeneralPage;
    std::auto_ptr<TEditTimedEventResourcesPage> _m_pResourcesPage;
};

#endif  /* HOMM3_EDITOR_EDITTIMEDEVENTSHEET_H */
