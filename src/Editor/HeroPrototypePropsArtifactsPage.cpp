// The artifacts page of the hero prototype sheet. The artifacts dialog
// takes the frame control's place and size; OK stores its artifacts when
// they changed.
#include "Editor/common.h"

#include "Editor/ArtifactsDlg.h"
#include "Editor/Hero.h"
#include "Editor/HeroPrototypePropsArtifactsPage.h"
#include "Editor/MapEditorText.h"

THeroPrototypePropsArtifactsPage::THeroPrototypePropsArtifactsPage(THeroPrototype* pNewPrototype,
                                                                   EGameVersion mapVersion)
    : Page(THeroPrototypePropsArtifactsPage::IDD),
      _m_pNewPrototype(pNewPrototype),
      _m_mapVersion(mapVersion),
      _m_bModified(false)
{
    setText(SHeroPrototypePropsArtifactsPageText::kCaptionStr);
}

THeroPrototypePropsArtifactsPage::~THeroPrototypePropsArtifactsPage()
{
}

void THeroPrototypePropsArtifactsPage::onInit()
{
    _m_bModified = false;
    Page::onInit();
    _m_pArtifactsDlg = std::make_unique<TArtifactsDlg>(*this, _m_mapVersion);
    dialogs::Control& frame = control(IDC_FRAME);
    _m_pArtifactsDlg->placeAt(frame);
    frame.remove();
    _m_pArtifactsDlg->setArtifacts(_m_pNewPrototype->getArtifacts());
}

void THeroPrototypePropsArtifactsPage::onOK()
{
    THeroPrototype::TArtifactContainer artifacts(_m_pArtifactsDlg->getArtifacts());
    if (artifacts != _m_pNewPrototype->getArtifacts()) {
        _m_bModified = true;
        _m_pNewPrototype->setArtifacts(artifacts);
    }
}
