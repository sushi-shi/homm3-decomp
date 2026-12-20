// The biography page of the hero prototype sheet. The prototype keeps LF
// line ends, the edit CR LF; OK stores the biography when it changed.
#include "Editor/stdafx.h"
#include "Editor/common.h"
#include "terrain.h"

#include <string>

#include "va.h"
#include "Editor/Hero.h"
#include "Editor/HeroPrototypePropsBiographyPage.h"
#include "Editor/MapEditorText.h"

THeroPrototypePropsBiographyPage::THeroPrototypePropsBiographyPage(const THeroPrototype& oldPrototype,
                                                                   THeroPrototype* pNewPrototype)
    : CPropertyPage(THeroPrototypePropsBiographyPage::IDD),
      _m_oldPrototype(oldPrototype),
      _m_pNewPrototype(pNewPrototype),
      _m_bModified(false)
{
    m_psp.pszTitle = m_strCaption = SHeroPrototypePropsBiographyPageText::kCaptionStr;
    m_psp.dwFlags |= PSP_USETITLE;
}

THeroPrototypePropsBiographyPage::~THeroPrototypePropsBiographyPage()
{
}

void THeroPrototypePropsBiographyPage::DoDataExchange(CDataExchange* pDX)
{
    DDX_Control(pDX, IDC_BIOGRAPHY_EDIT, _m_biographyEdit);
}

BEGIN_MESSAGE_MAP(THeroPrototypePropsBiographyPage, CPropertyPage)
END_MESSAGE_MAP()

BOOL THeroPrototypePropsBiographyPage::OnInitDialog()
{
    _m_bModified = false;
    CPropertyPage::OnInitDialog();
    CString biography(_m_pNewPrototype->getBiography().c_str());
    biography.Replace("\n", "\r\n");
    _m_biographyEdit.SetWindowText(biography);
    return TRUE;
}

void THeroPrototypePropsBiographyPage::OnOK()
{
    CPropertyPage::OnOK();
    CString biography;
    _m_biographyEdit.GetWindowText(biography);
    biography.Replace("\r\n", "\n");
    if (static_cast<LPCTSTR>(biography) != _m_pNewPrototype->getBiography()) {
        _m_bModified = true;
        _m_pNewPrototype->setBiography(std::string(biography));
    }
}
