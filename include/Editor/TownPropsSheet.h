// The town property sheet: the general, garrison, buildings, spells and
// timed events pages edit the town in a copy of the map, which OK stores
// back when a page changed it. The general page holds OK off while the
// custom name is blank.
#ifndef HOMM3_EDITOR_TOWNPROPSSHEET_H
#define HOMM3_EDITOR_TOWNPROPSSHEET_H

#include "fixed_ints.h"
#include "Dialogs/Dialog.h"
#include "Editor/GameMap.h"
#include "Editor/TownPropsBuildingsPage.h"
#include "Editor/TownPropsGarrisonPage.h"
#include "Editor/TownPropsGeneralPage.h"
#include "Editor/TownPropsSpellsPage.h"
#include "Editor/TownPropsTimedEventsPage.h"

// The sheet answers the general page through a private interface base.
class TTownPropsSheet : public dialogs::Sheet, private TTownPropsGeneralPageParentSheet {
public:
    TTownPropsSheet(TGameMap* pMap, bool bSecondLayer, u32 objID);

    // Stores the edited copy in the map when OK is pressed on a changed
    // one.
    i32 run() override;
    bool wasModified() const;

    void onEnableOK() override;
    void onDisableOK() override;

private:
    TGameMap* _m_pMap;
    TGameMap _m_newMap;
    TTownPropsGeneralPage _m_generalPage;
    TTownPropsGarrisonPage _m_garrisonPage;
    TTownPropsBuildingsPage _m_buildingsPage;
    TTownPropsSpellsPage _m_spellsPage;
    TTownPropsTimedEventsPage _m_timedEventsPage;
};

#endif
