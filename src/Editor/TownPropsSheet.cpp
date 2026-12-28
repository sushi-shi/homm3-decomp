// The town property sheet. Only the general page holds OK off, so the
// sheet enables and disables OK without counting.
#include "Editor/common.h"

#include <assert.h>

#include "adventureobjecttype.h"
#include "objnames.h"
#include "Editor/FormattedStdString.h"
#include "Editor/MapEditorText.h"
#include "Editor/TownPropsSheet.h"

TTownPropsSheet::TTownPropsSheet(TGameMap* pMap, bool bSecondLayer, u32 objID)
    : Sheet(TFormattedStdString(kObjectPropertiesCaptionFmtStr, akAdvObjectTypeTraits[TOWN].m_name)),
      _m_pMap(pMap),
      _m_newMap(*pMap),
      _m_generalPage(this, *pMap, _m_newMap, bSecondLayer, objID),
      _m_garrisonPage(*pMap, _m_newMap, bSecondLayer, objID),
      _m_buildingsPage(*pMap, _m_newMap, bSecondLayer, objID),
      _m_spellsPage(*pMap, _m_newMap, bSecondLayer, objID),
      _m_timedEventsPage(*pMap, _m_newMap, bSecondLayer, objID)
{
    assert(objID != TGameMap::TLayer::s_kInvalidObjID);
    addPage(_m_generalPage);
    addPage(_m_garrisonPage);
    addPage(_m_buildingsPage);
    addPage(_m_spellsPage);
    addPage(_m_timedEventsPage);
}

bool TTownPropsSheet::wasModified() const
{
    return _m_generalPage.wasModified() || _m_garrisonPage.wasModified() || _m_buildingsPage.wasModified()
           || _m_spellsPage.wasModified() || _m_timedEventsPage.wasModified();
}

void TTownPropsSheet::onEnableOK()
{
    control(IDOK).enable();
}

void TTownPropsSheet::onDisableOK()
{
    control(IDOK).enable(false);
}

i32 TTownPropsSheet::run()
{
    i32 result = Sheet::run();
    if (result == IDOK && wasModified())
        *_m_pMap = _m_newMap;
    return result;
}
