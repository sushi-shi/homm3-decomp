// The spells page of the hero prototype sheet. The spells dialog takes the
// frame control's place and size; OK stores its spells when they changed.
#include "Editor/common.h"

#include "Editor/SpellsDlg.h"
#include "Editor/Hero.h"
#include "Editor/HeroPrototypePropsSpellsPage.h"
#include "Editor/MapEditorText.h"

THeroPrototypePropsSpellsPage::THeroPrototypePropsSpellsPage(THeroPrototype* pNewPrototype, EGameVersion mapVersion)
    : Page(THeroPrototypePropsSpellsPage::IDD),
      _m_pNewPrototype(pNewPrototype),
      _m_mapVersion(mapVersion),
      _m_bModified(false)
{
    setText(SHeroPrototypePropsSpellsPageText::kCaptionStr);
}

THeroPrototypePropsSpellsPage::~THeroPrototypePropsSpellsPage()
{
}

void THeroPrototypePropsSpellsPage::onInit()
{
    Page::onInit();
    _m_pSpellsDlg = std::make_unique<TSpellsDlg>(*this, _m_mapVersion);
    dialogs::Control& frame = control(IDC_FRAME);
    _m_pSpellsDlg->placeAt(frame);
    frame.remove();
    _m_pSpellsDlg->setSpells(_m_pNewPrototype->getSpells());
}

void THeroPrototypePropsSpellsPage::onOK()
{
    THeroPrototype::TSpells spells(_m_pSpellsDlg->getSpells());
    if (spells != _m_pNewPrototype->getSpells()) {
        _m_bModified = true;
        _m_pNewPrototype->setSpells(spells);
    }
}
