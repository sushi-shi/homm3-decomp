// The biography page of the hero prototype sheet. The prototype keeps LF
// line ends, the edit CR LF; OK stores the biography when it changed.
#include "Editor/common.h"

#include <string>

#include "Editor/Hero.h"
#include "Editor/HeroPrototypePropsBiographyPage.h"
#include "Editor/MapEditorText.h"
#include "Editor/StringUtil.h"

THeroPrototypePropsBiographyPage::THeroPrototypePropsBiographyPage(THeroPrototype* pNewPrototype)
    : Page(THeroPrototypePropsBiographyPage::IDD),
      _m_pNewPrototype(pNewPrototype),
      _m_bModified(false)
{
    setText(SHeroPrototypePropsBiographyPageText::kCaptionStr);
}

THeroPrototypePropsBiographyPage::~THeroPrototypePropsBiographyPage()
{
}

void THeroPrototypePropsBiographyPage::onInit()
{
    _m_bModified = false;
    Page::onInit();
    std::string biography = _m_pNewPrototype->getBiography();
    replaceAll(biography, "\n", "\r\n");
    _m_biographyEdit.setText(biography);
}

void THeroPrototypePropsBiographyPage::onOK()
{
    std::string biography = _m_biographyEdit.text();
    replaceAll(biography, "\r\n", "\n");
    if (biography != _m_pNewPrototype->getBiography()) {
        _m_bModified = true;
        _m_pNewPrototype->setBiography(biography);
    }
}
