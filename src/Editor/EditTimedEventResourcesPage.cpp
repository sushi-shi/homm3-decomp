// The resources page of the timed event sheet: the resources the event
// gives or takes, edited in a resource quantities dialog that sits at the
// page's frame.
#include "Editor/common.h"

#include "Editor/EditTimedEventResourcesPage.h"
#include "Editor/MapEditorText.h"
#include "Editor/ResourceQuantitiesDlg.h"
#include "Editor/TimedEvent.h"

TEditTimedEventResourcesPage::TEditTimedEventResourcesPage(const TTimedEvent& event)
    : Page(TEditTimedEventResourcesPage::IDD),
      _m_pResourceQuantitiesDlg(std::make_unique<TResourceQuantitiesDlg>(event.getResourceQuantities()))
{
    setText(kResourcesPageCaptionStr);
}

TEditTimedEventResourcesPage::~TEditTimedEventResourcesPage() = default;

const TResourceQuantities& TEditTimedEventResourcesPage::getResourceQuantities() const
{
    return _m_pResourceQuantitiesDlg->getResourceQuantities();
}

bool TEditTimedEventResourcesPage::wasModified() const
{
    return _m_pResourceQuantitiesDlg->wasModified();
}

// Move the resource quantities dialog to the frame's top-left corner,
// after it in the tab order, before removing the frame. In the original the
// frame stayed, unseen behind the panel of the same size.
void TEditTimedEventResourcesPage::onInit()
{
    _m_pResourceQuantitiesDlg->create(*this);
    Page::onInit();
    dialogs::Control& frame = control(IDC_FRAME);
    _m_pResourceQuantitiesDlg->placeAt(frame);
    frame.remove();
}

void TEditTimedEventResourcesPage::onOK()
{
    Page::onOK();
    _m_pResourceQuantitiesDlg->onOK();
}
