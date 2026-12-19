// The town event property sheet. It shares the timed event sheet's caption
// and has no Apply button; after it closes, DoModal stores what each
// page's OK changed into its copy of the event.
//
// Evidence: h3maped 0x4181c2..0x418960; Loki h3maped object 97.
#include "Editor/stdafx.h"
#include "Editor/common.h"
#include "terrain.h"

#include <assert.h>

#include "va.h"
#include "Editor/EditTownEventSheet.h"
#include "Editor/MapEditorText.h"
#include "Editor/ResourceQuantities.h"

VA(0x00418396, 0x2f7)
TEditTownEventSheet::TEditTownEventSheet(CWnd* pParentWnd, const TPlayerMask& playersPresent, TTownType townType,
                                         EGameVersion mapVersion, const TTown::TTimedEvent& event)
    : CPropertySheet(kEditTimedEventSheetCaptionStr, pParentWnd),
      _m_event(event)
{
    assert(townType >= 0 && townType <= kNumTownTypes);
    m_psh.dwFlags |= PSH_NOAPPLYNOW;
    _m_pGeneralPage = std::auto_ptr<TEditTimedEventGeneralPage>(
        new TEditTimedEventGeneralPage(this, _m_event, playersPresent, mapVersion));
    if (!_m_pGeneralPage.get())
        throw TAllocationFailure();
    _m_pResourcesPage = std::auto_ptr<TEditTimedEventResourcesPage>(new TEditTimedEventResourcesPage(_m_event));
    if (!_m_pResourcesPage.get())
        throw TAllocationFailure();
    _m_pBuildingsPage =
        std::auto_ptr<TEditTownEventBuildingsPage>(new TEditTownEventBuildingsPage(_m_event, townType));
    if (!_m_pBuildingsPage.get())
        throw TAllocationFailure();
    _m_pCreaturesPage =
        std::auto_ptr<TEditTownEventCreaturesPage>(new TEditTownEventCreaturesPage(_m_event, townType));
    if (!_m_pCreaturesPage.get())
        throw TAllocationFailure();
    AddPage(_m_pGeneralPage.get());
    AddPage(_m_pResourcesPage.get());
    AddPage(_m_pBuildingsPage.get());
    AddPage(_m_pCreaturesPage.get());
}

VA_COMPGEN(0x0041868d, 0xf, IMPLICIT_DTOR, TTimedEvent)
VA_COMPGEN(0x004186cc, 0x1c, SCALAR_DELETING_DTOR, TEditTownEventSheet)

VA(0x004186e8, 0xbd)
TEditTownEventSheet::~TEditTownEventSheet()
{
    RemovePage(_m_pCreaturesPage.get());
    RemovePage(_m_pBuildingsPage.get());
    RemovePage(_m_pResourcesPage.get());
    RemovePage(_m_pGeneralPage.get());
}

VA(0x004187a5, 0x6)
BEGIN_MESSAGE_MAP(TEditTownEventSheet, CPropertySheet)
END_MESSAGE_MAP()

// Evidence: The button is fetched into a local first, as the other
// sheets do (HeroPrototypePropsSheet.cpp, TownPropsSheet.cpp). The linker
// folds these bodies with TTownPropsSheet's (0x4c6bd7, 0x4c6bee), which
// push the argument after the GetDlgItem call; the chained call pushes it
// before. LINK folds an out-of-line definition with out-of-line ones only,
// and Loki h3maped defines TEditTimedEventSheet's pair between
// _deleteAllPages and DoModal (0x081e71b8, 0x081e71dc).
void TEditTownEventSheet::onEnableOK()
{
    CWnd* pOKButton = GetDlgItem(IDOK);
    pOKButton->EnableWindow(TRUE);
}

void TEditTownEventSheet::onDisableOK()
{
    CWnd* pOKButton = GetDlgItem(IDOK);
    pOKButton->EnableWindow(FALSE);
}

VA(0x004187ab, 0x1a1)
int TEditTownEventSheet::DoModal()
{
    int result = CPropertySheet::DoModal();
    if (_m_pGeneralPage->wasModified()) {
        _m_event.setName(_m_pGeneralPage->getName());
        _m_event.setMessage(_m_pGeneralPage->getMessage());
        _m_event.setBApplyToHuman(_m_pGeneralPage->getBApplyToHuman());
        _m_event.setBApplyToComputer(_m_pGeneralPage->getBApplyToComputer());
        _m_event.setFirstOccurence(_m_pGeneralPage->getFirstOccurence());
        _m_event.setSubsequentInterval(_m_pGeneralPage->getSubsequentInterval());
        for (unsigned int player = 0; player < kNumPlayers; player++)
            _m_event.setBApplyToPlayer(TPlayer(player), _m_pGeneralPage->getBApplyToPlayer(TPlayer(player)));
    }
    if (_m_pResourcesPage->wasModified())
        _m_event.setResourceQuantities(_m_pResourcesPage->getResourceQuantities());
    if (_m_pBuildingsPage->wasModified())
        _m_event.setBuildMask(_m_pBuildingsPage->getBuildMask());
    if (_m_pCreaturesPage->wasModified())
        _m_event.setGeneratorBonuses(_m_pCreaturesPage->getGeneratorBonuses());
    return result;
}
