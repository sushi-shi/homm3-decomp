// The artifacts page of the hero prototype sheet. The artifacts dialog
// takes the frame control's place and size; OK stores its artifacts when
// they changed.
#include "Editor/stdafx.h"
#include "Editor/common.h"
#include "terrain.h"

#include "exceptions.h"
#include "va.h"
#include "Editor/ArtifactsDlg.h"
#include "Editor/Hero.h"
#include "Editor/HeroPrototypePropsArtifactsPage.h"
#include "Editor/MapEditorText.h"

THeroPrototypePropsArtifactsPage::THeroPrototypePropsArtifactsPage(const THeroPrototype& oldPrototype,
                                                                   THeroPrototype* pNewPrototype,
                                                                   EGameVersion mapVersion)
    : CPropertyPage(THeroPrototypePropsArtifactsPage::IDD),
      _m_oldPrototype(oldPrototype),
      _m_pNewPrototype(pNewPrototype),
      _m_mapVersion(mapVersion),
      _m_bModified(false)
{
    m_psp.pszTitle = m_strCaption = SHeroPrototypePropsArtifactsPageText::kCaptionStr;
    m_psp.dwFlags |= PSP_USETITLE;
}

THeroPrototypePropsArtifactsPage::~THeroPrototypePropsArtifactsPage()
{
}

void THeroPrototypePropsArtifactsPage::DoDataExchange(CDataExchange* pDX)
{
    CPropertyPage::DoDataExchange(pDX);
}

BEGIN_MESSAGE_MAP(THeroPrototypePropsArtifactsPage, CPropertyPage)
END_MESSAGE_MAP()

BOOL THeroPrototypePropsArtifactsPage::OnInitDialog()
{
    _m_bModified = false;
    CPropertyPage::OnInitDialog();
    _m_pArtifactsDlg = std::auto_ptr<TArtifactsDlg>(new TArtifactsDlg(this, _m_mapVersion));
    if (!_m_pArtifactsDlg.get())
        throw TAllocationFailure();
    CWnd* pFrame = GetDlgItem(IDC_FRAME);
    CRect rect;
    pFrame->GetWindowRect(&rect);
    ScreenToClient(&rect);
    _m_pArtifactsDlg->SetWindowPos(pFrame, rect.left, rect.top, rect.Width(), rect.Height(), 0);
    pFrame->DestroyWindow();
    _m_pArtifactsDlg->setArtifacts(_m_pNewPrototype->getArtifacts());
    return TRUE;
}

void THeroPrototypePropsArtifactsPage::OnOK()
{
    CPropertyPage::OnOK();
    THeroPrototype::TArtifactContainer artifacts(_m_pArtifactsDlg->getArtifacts());
    if (artifacts != _m_pNewPrototype->getArtifacts()) {
        _m_bModified = true;
        _m_pNewPrototype->setArtifacts(artifacts);
    }
}
