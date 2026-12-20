// The town property sheet. Only the general page holds OK off, so the
// sheet enables and disables OK without counting.
#include "Editor/stdafx.h"
#include "Editor/common.h"
#include "terrain.h"

#include <assert.h>

#include "adventureobjecttype.h"
#include "exceptions.h"
#include "objnames.h"
#include "va.h"
#include "Editor/FormattedString.h"
#include "Editor/MapEditorText.h"
#include "Editor/TownPropsBuildingsPage.h"
#include "Editor/TownPropsGarrisonPage.h"
#include "Editor/TownPropsSheet.h"
#include "Editor/TownPropsSpellsPage.h"
#include "Editor/TownPropsTimedEventsPage.h"

TTownPropsSheet::TTownPropsSheet(CWnd* pParentWnd, TGameMap* pMap, bool bSecondLayer, unsigned int objID)
    : CPropertySheet(TFormattedString(kObjectPropertiesCaptionFmtStr, akAdvObjectTypeTraits[TOWN].m_name),
                     pParentWnd),
      _m_pMap(pMap)
{
    assert(pMap != NULL);
    assert(objID != TGameMap::TLayer::s_kInvalidObjID);
    m_psh.dwFlags |= PSH_NOAPPLYNOW;
    _m_pNewMap = std::auto_ptr<TGameMap>(new TGameMap(*_m_pMap));
    if (!_m_pNewMap.get())
        throw TAllocationFailure();
    _m_pGeneralPage = std::auto_ptr<TTownPropsGeneralPage>(
        new TTownPropsGeneralPage(this, *_m_pMap, *_m_pNewMap, bSecondLayer, objID));
    if (!_m_pGeneralPage.get())
        throw TAllocationFailure();
    _m_pGarrisonPage =
        std::auto_ptr<TTownPropsGarrisonPage>(new TTownPropsGarrisonPage(*_m_pMap, *_m_pNewMap, bSecondLayer, objID));
    if (!_m_pGarrisonPage.get())
        throw TAllocationFailure();
    _m_pBuildingsPage =
        std::auto_ptr<TTownPropsBuildingsPage>(new TTownPropsBuildingsPage(*_m_pMap, *_m_pNewMap, bSecondLayer, objID));
    if (!_m_pBuildingsPage.get())
        throw TAllocationFailure();
    _m_pSpellsPage = std::auto_ptr<TTownPropsSpellsPage>(new TTownPropsSpellsPage(*_m_pMap, *_m_pNewMap, bSecondLayer, objID));
    if (!_m_pSpellsPage.get())
        throw TAllocationFailure();
    _m_pTimedEventsPage =
        std::auto_ptr<TTownPropsTimedEventsPage>(new TTownPropsTimedEventsPage(*_m_pMap, *_m_pNewMap, bSecondLayer, objID));
    if (!_m_pTimedEventsPage.get())
        throw TAllocationFailure();
    AddPage(_m_pGeneralPage.get());
    AddPage(_m_pGarrisonPage.get());
    AddPage(_m_pBuildingsPage.get());
    AddPage(_m_pSpellsPage.get());
    AddPage(_m_pTimedEventsPage.get());
}

TTownPropsSheet::~TTownPropsSheet()
{
    RemovePage(_m_pTimedEventsPage.get());
    RemovePage(_m_pSpellsPage.get());
    RemovePage(_m_pBuildingsPage.get());
    RemovePage(_m_pGarrisonPage.get());
    RemovePage(_m_pGeneralPage.get());
}

bool TTownPropsSheet::wasModified() const
{
    return _m_pGeneralPage->wasModified() || _m_pGarrisonPage->wasModified() || _m_pBuildingsPage->wasModified()
           || _m_pSpellsPage->wasModified() || _m_pTimedEventsPage->wasModified();
}

void TTownPropsSheet::onEnableOK()
{
    CWnd* pOKButton = GetDlgItem(IDOK);
    pOKButton->EnableWindow(TRUE);
}

void TTownPropsSheet::onDisableOK()
{
    CWnd* pOKButton = GetDlgItem(IDOK);
    pOKButton->EnableWindow(FALSE);
}

BEGIN_MESSAGE_MAP(TTownPropsSheet, CPropertySheet)
END_MESSAGE_MAP()

int TTownPropsSheet::DoModal()
{
    int result = CPropertySheet::DoModal();
    if (result == IDOK && wasModified())
        *_m_pMap = *_m_pNewMap;
    return result;
}
