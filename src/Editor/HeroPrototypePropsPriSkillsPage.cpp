// The primary skills page of the hero prototype sheet. The primary skills
// dialog takes the frame control's place and size; OK stores its skills
// when they changed.
//
// Evidence: h3maped 0x456b9c..0x456fc5; GOG only.
#include "Editor/stdafx.h"
#include "Editor/common.h"
#include "terrain.h"

#include "exceptions.h"
#include "va.h"
#include "Editor/PrimarySkillsDlg.h"
#include "Editor/Hero.h"
#include "Editor/HeroPrototypePropsPriSkillsPage.h"
#include "Editor/MapEditorText.h"

VA(0x00456d70, 0x7c)
THeroPrototypePropsPriSkillsPage::THeroPrototypePropsPriSkillsPage(const THeroPrototype& oldPrototype, THeroPrototype* pNewPrototype)
    : CPropertyPage(THeroPrototypePropsPriSkillsPage::IDD),
      _m_oldPrototype(oldPrototype),
      _m_pNewPrototype(pNewPrototype),
      _m_bModified(false)
{
    m_psp.pszTitle = m_strCaption = SHeroPrototypePropsPriSkillsPageText::kCaptionStr;
    m_psp.dwFlags |= PSP_USETITLE;
}

VA_COMPGEN(0x00456dec, 0x1c, SCALAR_DELETING_DTOR, THeroPrototypePropsPriSkillsPage)

VA(0x00456e08, 0x3e)
THeroPrototypePropsPriSkillsPage::~THeroPrototypePropsPriSkillsPage()
{
}

// Evidence: Folded by /OPT:ICF onto the secondary skills page's
// (0x45726f), which this page's vtable slot reaches.
void THeroPrototypePropsPriSkillsPage::DoDataExchange(CDataExchange* pDX)
{
    CPropertyPage::DoDataExchange(pDX);
}

VA(0x00456e46, 0x6)
BEGIN_MESSAGE_MAP(THeroPrototypePropsPriSkillsPage, CPropertyPage)
END_MESSAGE_MAP()

VA(0x00456e4c, 0x107)
BOOL THeroPrototypePropsPriSkillsPage::OnInitDialog()
{
    _m_bModified = false;
    CPropertyPage::OnInitDialog();
    _m_pPrimarySkillsDlg = std::auto_ptr<TPrimarySkillsDlg>(new TPrimarySkillsDlg(this));
    if (!_m_pPrimarySkillsDlg.get())
        throw TAllocationFailure();
    CWnd* pFrame = GetDlgItem(IDC_FRAME);
    CRect rect;
    pFrame->GetWindowRect(&rect);
    ScreenToClient(&rect);
    _m_pPrimarySkillsDlg->SetWindowPos(pFrame, rect.left, rect.top, rect.Width(), rect.Height(), 0);
    pFrame->DestroyWindow();
    _m_pPrimarySkillsDlg->setPrimarySkills(_m_pNewPrototype->getPrimarySkills());
    return TRUE;
}

VA(0x00456f53, 0x72)
void THeroPrototypePropsPriSkillsPage::OnOK()
{
    CPropertyPage::OnOK();
    TArray<unsigned int, kNumPrimarySkills> skills = _m_pPrimarySkillsDlg->getPrimarySkills();
    if (!(skills == _m_pNewPrototype->getPrimarySkills())) {
        _m_bModified = true;
        _m_pNewPrototype->setPrimarySkills(skills);
    }
}
