// The town event property sheet. It shares the timed event sheet's caption
// and has no Apply button; after it closes, DoModal stores what each
// page's OK changed into its copy of the event.
#include "Editor/stdafx.h"
#include "Editor/common.h"
#include "terrain.h"

#include <assert.h>

#include "va.h"
#include "Editor/EditTownEventSheet.h"
#include "Editor/MapEditorText.h"
#include "Editor/ResourceQuantities.h"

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

TEditTownEventSheet::~TEditTownEventSheet()
{
    RemovePage(_m_pCreaturesPage.get());
    RemovePage(_m_pBuildingsPage.get());
    RemovePage(_m_pResourcesPage.get());
    RemovePage(_m_pGeneralPage.get());
}

BEGIN_MESSAGE_MAP(TEditTownEventSheet, CPropertySheet)
END_MESSAGE_MAP()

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
