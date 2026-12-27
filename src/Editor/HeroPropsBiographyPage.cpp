// The biography page of the hero property sheets. The edit shows line
// breaks as "\r\n"; the hero keeps them as "\n". An uncustomized hero
// keeps an empty biography.
#include "Editor/common.h"

#include "Editor/Hero.h"
#include "Editor/HeroPropsBiographyPage.h"
#include "Editor/MapEditorText.h"
#include "Editor/StringUtil.h"

THeroPropsBiographyPage::THeroPropsBiographyPage(const THero* pOldHero, THero* pNewHero, EGameVersion mapVersion)
    : Page(THeroPropsBiographyPage::IDD),
      _m_pOldHero(pOldHero),
      _m_pNewHero(pNewHero),
      _m_mapVersion(mapVersion),
      _m_bModified(false)
{
    setText(SHeroPropsBiographyPageText::kCaptionStr);
    onClick(IDC_CUSTOM_BIOGRAPHY_CHECK, &THeroPropsBiographyPage::OnCustomizeCheck);
}

THeroPropsBiographyPage::~THeroPropsBiographyPage()
{
}

void THeroPropsBiographyPage::setDefaultBiography(const std::string& biography)
{
    _m_defaultBiography = biography;
    replaceAll(_m_defaultBiography, "\n", "\r\n");
    if (!_m_bCustomBiography)
        _m_biographyEdit.setText(_m_defaultBiography);
}

void THeroPropsBiographyPage::onInit()
{
    control(IDC_CUSTOM_BIOGRAPHY_CHECK).setText(SHeroPropsBiographyPageText::kCustomizeCheckStr);
    _m_bModified = false;
    _m_customBiography = _m_pNewHero->getBiography();
    replaceAll(_m_customBiography, "\n", "\r\n");
    _m_bCustomBiography = _m_pNewHero->getBCustomBiography();
    Page::onInit();
    _m_customizeCheck.setCheck(_m_bCustomBiography);
    if (_m_mapVersion < GAME_VERSION_AB)
        _m_customizeCheck.enable(false);
    _m_biographyEdit.setText(_m_bCustomBiography ? _m_customBiography : _m_defaultBiography);
    if (!_m_bCustomBiography)
        _m_biographyEdit.enable(false);
}

void THeroPropsBiographyPage::onOK()
{
    if (_m_bCustomBiography) {
        _m_pNewHero->setBCustomBiography(true);
        _m_customBiography = _m_biographyEdit.text();
        replaceAll(_m_customBiography, "\r\n", "\n");
        _m_pNewHero->setBiography(_m_customBiography);
    } else {
        _m_pNewHero->setBCustomBiography(false);
        _m_pNewHero->setBiography(std::string());
    }
    _m_bModified = _m_bModified || _m_pOldHero->getBCustomBiography() != _m_pNewHero->getBCustomBiography()
                   || _m_pOldHero->getBiography() != _m_pNewHero->getBiography();
}

// Customizing shows the custom biography kept so far; uncustomizing keeps
// the edit's text and shows the default again, disabled.
void THeroPropsBiographyPage::OnCustomizeCheck()
{
    if (_m_customizeCheck.check()) {
        if (!_m_bCustomBiography) {
            _m_biographyEdit.setText(_m_customBiography);
            _m_biographyEdit.enable();
            _m_bCustomBiography = true;
        }
    } else if (_m_bCustomBiography) {
        _m_customBiography = _m_biographyEdit.text();
        _m_biographyEdit.enable(false);
        _m_biographyEdit.setText(_m_defaultBiography);
        _m_bCustomBiography = false;
    }
}
