// The timed event property sheet. It has no Apply button; after it
// closes, DoModal stores what each page's OK changed into its copy of the
// event, which the caller reads with getEvent.
#include "Editor/stdafx.h"
#include "Editor/common.h"

#include "va.h"
#include "Editor/EditTimedEventSheet.h"
#include "Editor/MapEditorText.h"
#include "Editor/ResourceQuantities.h"

TEditTimedEventSheet::TEditTimedEventSheet(CWnd* pParentWnd, const TPlayerMask& playersPresent,
                                           EGameVersion mapVersion, const TTimedEvent& event)
    : CPropertySheet(kEditTimedEventSheetCaptionStr, pParentWnd),
      _m_event(event)
{
    m_psh.dwFlags |= PSH_NOAPPLYNOW;
    _m_pGeneralPage = std::auto_ptr<TEditTimedEventGeneralPage>(
        new TEditTimedEventGeneralPage(this, _m_event, playersPresent, mapVersion));
    if (!_m_pGeneralPage.get())
        throw TAllocationFailure();
    _m_pResourcesPage = std::auto_ptr<TEditTimedEventResourcesPage>(new TEditTimedEventResourcesPage(_m_event));
    if (!_m_pResourcesPage.get())
        throw TAllocationFailure();
    AddPage(_m_pGeneralPage.get());
    AddPage(_m_pResourcesPage.get());
}

TEditTimedEventSheet::~TEditTimedEventSheet()
{
    RemovePage(_m_pResourcesPage.get());
    RemovePage(_m_pGeneralPage.get());
}

BEGIN_MESSAGE_MAP(TEditTimedEventSheet, CPropertySheet)
END_MESSAGE_MAP()

void TEditTimedEventSheet::onEnableOK()
{
    CWnd* pOKButton = GetDlgItem(IDOK);
    pOKButton->EnableWindow(TRUE);
}

void TEditTimedEventSheet::onDisableOK()
{
    CWnd* pOKButton = GetDlgItem(IDOK);
    pOKButton->EnableWindow(FALSE);
}

int TEditTimedEventSheet::DoModal()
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
    return result;
}
