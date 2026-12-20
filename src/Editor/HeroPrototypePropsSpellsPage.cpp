// The spells page of the hero prototype sheet. The spells dialog takes the
// frame control's place and size; OK stores its spells when they changed.
#include "Editor/stdafx.h"
#include "Editor/common.h"
#include "terrain.h"

#include "exceptions.h"
#include "va.h"
#include "Editor/SpellsDlg.h"
#include "Editor/Hero.h"
#include "Editor/HeroPrototypePropsSpellsPage.h"
#include "Editor/MapEditorText.h"

THeroPrototypePropsSpellsPage::THeroPrototypePropsSpellsPage(const THeroPrototype& oldPrototype, THeroPrototype* pNewPrototype, EGameVersion mapVersion)
    : CPropertyPage(THeroPrototypePropsSpellsPage::IDD),
      _m_oldPrototype(oldPrototype),
      _m_pNewPrototype(pNewPrototype),
      _m_mapVersion(mapVersion),
      _m_bModified(false)
{
    m_psp.pszTitle = m_strCaption = SHeroPrototypePropsSpellsPageText::kCaptionStr;
    m_psp.dwFlags |= PSP_USETITLE;
}

THeroPrototypePropsSpellsPage::~THeroPrototypePropsSpellsPage()
{
}

void THeroPrototypePropsSpellsPage::DoDataExchange(CDataExchange* pDX)
{
    CPropertyPage::DoDataExchange(pDX);
}

BEGIN_MESSAGE_MAP(THeroPrototypePropsSpellsPage, CPropertyPage)
END_MESSAGE_MAP()

BOOL THeroPrototypePropsSpellsPage::OnInitDialog()
{
    CPropertyPage::OnInitDialog();
    _m_pSpellsDlg = std::auto_ptr<TSpellsDlg>(new TSpellsDlg(this, _m_mapVersion));
    if (!_m_pSpellsDlg.get())
        throw TAllocationFailure();
    CWnd* pFrame = GetDlgItem(IDC_FRAME);
    CRect rect;
    pFrame->GetWindowRect(&rect);
    ScreenToClient(&rect);
    _m_pSpellsDlg->SetWindowPos(pFrame, rect.left, rect.top, rect.Width(), rect.Height(), 0);
    pFrame->DestroyWindow();
    _m_pSpellsDlg->setSpells(_m_pNewPrototype->getSpells());
    return TRUE;
}

void THeroPrototypePropsSpellsPage::OnOK()
{
    CPropertyPage::OnOK();
    THeroPrototype::TSpells spells(_m_pSpellsDlg->getSpells());
    if (spells != _m_pNewPrototype->getSpells()) {
        _m_bModified = true;
        _m_pNewPrototype->setSpells(spells);
    }
}
