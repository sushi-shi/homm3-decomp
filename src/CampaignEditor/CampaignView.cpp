// The campaign view.
#include "CampaignEditor/common.h"

#include "campaignmap.h"
#include "CampaignEditor/Campaign.h"
#include "CampaignEditor/CampaignDoc.h"
#include "CampaignEditor/CampaignPropsDlg.h"
#include "CampaignEditor/CampaignView.h"
#include "CampaignEditor/resource.h"
#include "CampaignEditor/ScenarioPropsSheet.h"

TCampaignView::TCampaignView(TCampaignDoc* pDocument, TStatusUI* pStatusUI)
    : Dialog(dialogs::kEmptyPanel), _m_pDocument(pDocument), _m_pStatusUI(pStatusUI),
      _m_mapWnd(static_cast<TCampaignMapWnd&>(
          adopt(make_unique<TCampaignMapWnd>(static_cast<TCampaignMapWndClient*>(this)))))
{
    show();
    onCommand(ID_CAMPAIGN_PROPERTIES, &TCampaignView::OnCampaignProperties);
}

const TCampaign* TCampaignView::getCampaign()
{
    return GetDocument()->getCampaign();
}

void TCampaignView::selectScenario(i32 scenario)
{
    _m_pStatusUI->setScenarioName(getCampaign()->getMapTraits().m_akRegionTraits[scenario].m_name);
}

void TCampaignView::editScenario(i32 scenario)
{
    TCampaignDoc* pDoc = GetDocument();
    TScenarioPropsSheet sheet(pDoc, scenario);
    sheet.run();
    if (sheet.wasModified()) {
        pDoc->SetModifiedFlag();
        pDoc->UpdateAllViews();
    }
}

void TCampaignView::onSize()
{
    _m_mapWnd.setRect({ 0, 0, rect().width, rect().height });
    _m_mapWnd.OnSize();
}

void TCampaignView::OnInitialUpdate()
{
    _m_mapWnd.initialUpdate();
}

void TCampaignView::OnUpdate()
{
    _m_mapWnd.update();
}

void TCampaignView::OnCampaignProperties()
{
    TCampaignPropsDlg dlg(GetDocument());
    dlg.run();
}
