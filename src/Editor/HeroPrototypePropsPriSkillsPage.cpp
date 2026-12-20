// The primary skills page of the hero prototype sheet. The primary skills
// dialog takes the frame control's place and size; OK stores its skills
// when they changed.
#include "Editor/stdafx.h"
#include "Editor/common.h"
#include "terrain.h"

#include "exceptions.h"
#include "va.h"
#include "Editor/PrimarySkillsDlg.h"
#include "Editor/Hero.h"
#include "Editor/HeroPrototypePropsPriSkillsPage.h"
#include "Editor/MapEditorText.h"

THeroPrototypePropsPriSkillsPage::THeroPrototypePropsPriSkillsPage(const THeroPrototype& oldPrototype, THeroPrototype* pNewPrototype)
    : CPropertyPage(THeroPrototypePropsPriSkillsPage::IDD),
      _m_oldPrototype(oldPrototype),
      _m_pNewPrototype(pNewPrototype),
      _m_bModified(false)
{
    m_psp.pszTitle = m_strCaption = SHeroPrototypePropsPriSkillsPageText::kCaptionStr;
    m_psp.dwFlags |= PSP_USETITLE;
}

THeroPrototypePropsPriSkillsPage::~THeroPrototypePropsPriSkillsPage()
{
}

void THeroPrototypePropsPriSkillsPage::DoDataExchange(CDataExchange* pDX)
{
    CPropertyPage::DoDataExchange(pDX);
}

BEGIN_MESSAGE_MAP(THeroPrototypePropsPriSkillsPage, CPropertyPage)
END_MESSAGE_MAP()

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

void THeroPrototypePropsPriSkillsPage::OnOK()
{
    CPropertyPage::OnOK();
    TArray<unsigned int, kNumPrimarySkills> skills = _m_pPrimarySkillsDlg->getPrimarySkills();
    if (!(skills == _m_pNewPrototype->getPrimarySkills())) {
        _m_bModified = true;
        _m_pNewPrototype->setPrimarySkills(skills);
    }
}
