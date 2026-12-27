// The prologue and epilogue pages of the scenario properties sheet.
#include "CampaignEditor/common.h"

#include "bitmap16.h"
#include "campaignmovie.h"
#include "campaignmusic.h"
#include "resourcemanager.h"
#include "resourceptr.h"
#include "CampaignEditor/Campaign.h"
#include "CampaignEditor/CampaignEditorText.h"
#include "CampaignEditor/DialogUtil.h"
#include "CampaignEditor/ScenarioPropsProloguePage.h"

TScenarioPropsProloguePageBase::TScenarioPropsProloguePageBase(const TScenario& oldScenario, TScenario& newScenario,
                                                               i32 campaignVersion, const std::string& caption)
    : Page(TScenarioPropsProloguePageBase::IDD),
      _m_oldScenario(oldScenario),
      _m_newScenario(newScenario),
      _m_campaignVersion(campaignVersion),
      _m_bModified(false),
      _m_bInitialized(false)
{
    setText(caption);
    onClick(IDC_HAS_PROLOGUE_CHECK, &TScenarioPropsProloguePageBase::OnHasPrologueCheck);
    onSelect(IDC_MOVIE_COMBO, &TScenarioPropsProloguePageBase::OnSelChangeMovieCombo);
}

void TScenarioPropsProloguePageBase::update()
{
    if (_m_bInitialized)
        enable(_m_newScenario.getMap() != NULL);
}

void TScenarioPropsProloguePageBase::_showPrologue(const TScenarioPrologue* pPrologue)
{
    if (pPrologue != NULL) {
        _m_hasPrologueCheck.setCheck(1);
        _m_movieCombo.enable();
        _m_movieCombo.select(_m_movieCombo.itemWith(pPrologue->getMovie()));
        OnSelChangeMovieCombo();
        _m_musicList.enable();
        i32 index = _m_musicList.itemWith(pPrologue->getMusic());
        _m_musicList.select(index);
        _m_musicList.setTop(index);
        _m_messageEdit.enable();
        _m_messageEdit.setText(toEditText(pPrologue->getText()));
    } else {
        _m_hasPrologueCheck.setCheck(0);
        _m_previewStatic.setImage({});
        _m_movieCombo.select(-1);
        _m_movieCombo.enable(false);
        _m_musicList.select(-1);
        _m_musicList.setTop(0);
        _m_musicList.enable(false);
        _m_messageEdit.setText("");
        _m_messageEdit.enable(false);
    }
}

void TScenarioPropsProloguePageBase::_getPrologue(std::auto_ptr<TScenarioPrologue>& pPrologue)
{
    if (_m_hasPrologueCheck.check() != 0) {
        const TScenarioPrologue* pOldPrologue = getPrologue(_m_newScenario);
        i32 movie = _m_movieCombo.selectedData(pOldPrologue != NULL ? pOldPrologue->getMovie() : 0);
        i32 music = _m_musicList.selectedData(pOldPrologue != NULL ? pOldPrologue->getMusic() : 0);
        pPrologue = std::auto_ptr<TScenarioPrologue>(
            new TScenarioPrologue(movie, music, fromEditText(_m_messageEdit.text())));
    } else {
        pPrologue = std::auto_ptr<TScenarioPrologue>();
    }
}

void TScenarioPropsProloguePageBase::onEnable(bool bEnable)
{
    if (!bEnable)
        _showPrologue(NULL);
    Page::onEnable(bEnable);
    for (dialogs::Control* pChild : children())
        pChild->enable(bEnable);
    if (bEnable)
        _showPrologue(NULL);
}

void TScenarioPropsProloguePageBase::onInit()
{
    control(IDC_MOVIE_STATIC).setText(SScenarioPropsProloguePageText::kMoviesStaticStr);
    control(IDC_MUSIC_LIST_STATIC).setText(SScenarioPropsProloguePageText::kSoundtrackStaticStr);
    control(IDC_MESSAGE_STATIC).setText(SScenarioPropsProloguePageText::kMessageStaticStr);
    _m_bModified = false;
    Page::onInit();
    _m_hasPrologueCheck.setText(getCheckText());
    u32 numMovies = _m_campaignVersion >= eCampaignVersionShadowOfDeath
        ? CAMPAIGN_MOVIE_COUNT : CAMPAIGN_MOVIE_COUNT_AB;
    for (u32 movie = 0; movie < numMovies; movie++)
        _m_movieCombo.setItemData(_m_movieCombo.add(g_campaignMovieTraits[movie].m_name), movie);
    u32 numMusic = _m_campaignVersion >= eCampaignVersionShadowOfDeath ? CAMPAIGN_MUSIC_CUE_COUNT
                                                                                 : CAMPAIGN_MUSIC_CUE_COUNT - 1;
    for (u32 music = 0; music < numMusic; music++)
        _m_musicList.setItemData(_m_musicList.add(g_campaignMusicTraits[music].m_track), music);
    _m_bInitialized = true;
    if (_m_newScenario.getMap() != NULL)
        _showPrologue(getPrologue(_m_newScenario));
    else
        enable(false);
}

void TScenarioPropsProloguePageBase::onOK()
{
    Page::onOK();
    if (_m_newScenario.getMap() != NULL) {
        std::auto_ptr<TScenarioPrologue> pPrologue;
        _getPrologue(pPrologue);
        if (pPrologue.get() != NULL) {
            if (getPrologue(_m_newScenario) == NULL || *getPrologue(_m_newScenario) != *pPrologue)
                setPrologue(_m_newScenario, pPrologue);
        } else if (getPrologue(_m_newScenario) != NULL) {
            removePrologue(_m_newScenario);
        }
    }
    _m_bModified = _m_bModified
                   || (getPrologue(_m_oldScenario) != NULL) != (getPrologue(_m_newScenario) != NULL)
                   || (getPrologue(_m_newScenario) != NULL
                       && *getPrologue(_m_oldScenario) != *getPrologue(_m_newScenario));
}

void TScenarioPropsProloguePageBase::OnHasPrologueCheck()
{
    if (_m_hasPrologueCheck.check()) {
        TScenarioPrologue prologue;
        _showPrologue(&prologue);
    } else {
        _showPrologue(NULL);
    }
}

// Show the chosen movie's preview, one picture of it.
void TScenarioPropsProloguePageBase::OnSelChangeMovieCombo()
{
    if (_m_movieCombo.selected() == -1) {
        _m_previewStatic.setImage({});
        return;
    }
    i32 movie = _m_movieCombo.itemData(_m_movieCombo.selected());
    TResourcePtr<Bitmap16Bit> pImage(ResourceManager::GetBitmap16(g_campaignMovieTraits[movie].m_imageName));
    if (pImage.get() == NULL)
        throw TRuntimeError();
    _m_previewStatic.setImage(dialogs::imageFrom15Bit(pImage->GetMap(), pImage->GetWidth(), pImage->GetHeight(),
                                                      pImage->GetPitch() / Bitmap16Bit::PixelSize));
}

TScenarioPropsProloguePage::TScenarioPropsProloguePage(const TScenario& oldScenario, TScenario& newScenario,
                                                       i32 campaignVersion)
    : TScenarioPropsProloguePageBase(oldScenario, newScenario, campaignVersion, kProloguePageTitleStr)
{
}

std::string TScenarioPropsProloguePage::getCheckText() const
{
    return kWithPrologueStr;
}

const TScenarioPrologue* TScenarioPropsProloguePage::getPrologue(const TScenario& scenario) const
{
    return scenario.getPrologue();
}

void TScenarioPropsProloguePage::setPrologue(TScenario& scenario, std::auto_ptr<TScenarioPrologue> pPrologue) const
{
    scenario.setPrologue(pPrologue);
}

void TScenarioPropsProloguePage::removePrologue(TScenario& scenario) const
{
    scenario.removePrologue();
}

TScenarioPropsEpiloguePage::TScenarioPropsEpiloguePage(const TScenario& oldScenario, TScenario& newScenario,
                                                       i32 campaignVersion)
    : TScenarioPropsProloguePageBase(oldScenario, newScenario, campaignVersion, kEpiloguePageTitleStr)
{
}

std::string TScenarioPropsEpiloguePage::getCheckText() const
{
    return kWithEpiloguePresentStr;
}

const TScenarioPrologue* TScenarioPropsEpiloguePage::getPrologue(const TScenario& scenario) const
{
    return scenario.getEpilogue();
}

void TScenarioPropsEpiloguePage::setPrologue(TScenario& scenario, std::auto_ptr<TScenarioPrologue> pPrologue) const
{
    scenario.setEpilogue(pPrologue);
}

void TScenarioPropsEpiloguePage::removePrologue(TScenario& scenario) const
{
    scenario.removeEpilogue();
}
