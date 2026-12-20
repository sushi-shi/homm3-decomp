// The prologue and epilogue pages of the scenario properties sheet. The
// movie previews are drawn once from their images and kept.
#include "CampaignEditor/stdafx.h"
#include "CampaignEditor/common.h"

#include <string>

#include "bitmap16.h"
#include "campaignmovie.h"
#include "campaignmusic.h"
#include "resourcemanager.h"
#include "resourceptr.h"
#include "va.h"
#include "Editor/DIBSection.h"
#include "Editor/GDIObjectSelector.h"
#include "CampaignEditor/Campaign.h"
#include "CampaignEditor/CampaignEditorText.h"
#include "CampaignEditor/ScenarioPropsProloguePage.h"

TScenarioPropsProloguePageBase::TScenarioPropsProloguePageBase(const TScenario& oldScenario, TScenario& newScenario,
                                                               int campaignVersion, const CString& caption,
                                                               UINT nIDHelp)
    : CPropertyPage(TScenarioPropsProloguePageBase::IDD),
      _m_oldScenario(oldScenario),
      _m_newScenario(newScenario),
      _m_campaignVersion(campaignVersion),
      _m_bModified(false),
      _m_bInitialized(false)
{
    m_psp.pszTitle = m_strCaption = caption;
    m_psp.dwFlags |= PSP_USETITLE;
    m_nIDHelp = nIDHelp;
}

TScenarioPropsProloguePageBase::~TScenarioPropsProloguePageBase()
{
}

void TScenarioPropsProloguePageBase::update()
{
    if (_m_bInitialized)
        EnableWindow(_m_newScenario.getMap() != NULL);
}

void TScenarioPropsProloguePageBase::_showPrologue(const TScenarioPrologue* pPrologue)
{
    if (pPrologue != NULL) {
        _m_hasPrologueCheck.SetCheck(BST_CHECKED);
        _m_movieCombo.EnableWindow(TRUE);
        int index = 0;
        while (_m_movieCombo.GetItemData(index) != pPrologue->getMovie())
            index++;
        _m_movieCombo.SetCurSel(index);
        OnSelChangeMovieCombo();
        _m_musicList.EnableWindow(TRUE);
        index = 0;
        while (_m_musicList.GetItemData(index) != pPrologue->getMusic())
            index++;
        _m_musicList.SetCurSel(index);
        _m_musicList.SetTopIndex(index);
        _m_messageEdit.EnableWindow(TRUE);
        CString text(pPrologue->getText().c_str());
        text.Replace("\n", "\r\n");
        _m_messageEdit.SetWindowText(text);
    } else {
        _m_hasPrologueCheck.SetCheck(BST_UNCHECKED);
        _m_previewStatic.SetBitmap(NULL);
        BITMAP bm;
        _m_previewBitmap.GetBitmap(&bm);
        {
            CDC dc;
            {
                CClientDC clientDC(&_m_previewStatic);
                dc.CreateCompatibleDC(&clientDC);
            }
            TGDIObjectSelector<CBitmap> bitmapSelector(&dc, &_m_previewBitmap);
            {
                CBrush brush(::GetSysColor(COLOR_BTNFACE));
                TGDIObjectSelector<CBrush> brushSelector(&dc, &brush);
                dc.PatBlt(0, 0, bm.bmWidth, bm.bmHeight, PATCOPY);
            }
        }
        _m_previewStatic.SetBitmap(_m_previewBitmap);
        _m_movieCombo.SetCurSel(-1);
        _m_movieCombo.EnableWindow(FALSE);
        _m_musicList.SetCurSel(-1);
        _m_musicList.SetTopIndex(0);
        _m_musicList.EnableWindow(FALSE);
        _m_messageEdit.SetWindowText("");
        _m_messageEdit.EnableWindow(FALSE);
    }
}

void TScenarioPropsProloguePageBase::_getPrologue(std::auto_ptr<TScenarioPrologue>& pPrologue)
{
    if (_m_hasPrologueCheck.GetCheck() != 0) {
        int movie = _m_movieCombo.GetItemData(_m_movieCombo.GetCurSel());
        int music = _m_musicList.GetItemData(_m_musicList.GetCurSel());
        CString text;
        _m_messageEdit.GetWindowText(text);
        text.Replace("\r\n", "\n");
        pPrologue = std::auto_ptr<TScenarioPrologue>(new TScenarioPrologue(movie, music, std::string(text)));
        if (pPrologue.get() == NULL)
            throw TAllocationFailure();
    } else {
        pPrologue = std::auto_ptr<TScenarioPrologue>();
    }
}

void TScenarioPropsProloguePageBase::DoDataExchange(CDataExchange* pDX)
{
    DDX_Control(pDX, IDC_MESSAGE_STATIC, _m_messageStatic);
    DDX_Control(pDX, IDC_MUSIC_LIST_STATIC, _m_musicStatic);
    DDX_Control(pDX, IDC_MOVIE_STATIC, _m_movieStatic);
    DDX_Control(pDX, IDC_MESSAGE_EDIT, _m_messageEdit);
    DDX_Control(pDX, IDC_MUSIC_LIST, _m_musicList);
    DDX_Control(pDX, IDC_MOVIE_COMBO, _m_movieCombo);
    DDX_Control(pDX, IDC_PREVIEW_STATIC, _m_previewStatic);
    DDX_Control(pDX, IDC_HAS_PROLOGUE_CHECK, _m_hasPrologueCheck);
}

BEGIN_MESSAGE_MAP(TScenarioPropsProloguePageBase, CPropertyPage)
    ON_WM_DESTROY()
    ON_BN_CLICKED(IDC_HAS_PROLOGUE_CHECK, OnHasPrologueCheck)
    ON_CBN_SELCHANGE(IDC_MOVIE_COMBO, OnSelChangeMovieCombo)
    ON_WM_ENABLE()
END_MESSAGE_MAP()

void TScenarioPropsProloguePageBase::OnDestroy()
{
    _m_bInitialized = false;
    CPropertyPage::OnDestroy();
}

void TScenarioPropsProloguePageBase::OnEnable(BOOL bEnable)
{
    if (!bEnable)
        _showPrologue(NULL);
    CPropertyPage::OnEnable(bEnable);
    for (CWnd* pChild = GetWindow(GW_CHILD); pChild != NULL; pChild = pChild->GetWindow(GW_HWNDNEXT))
        pChild->EnableWindow(bEnable);
    if (bEnable)
        _showPrologue(NULL);
}

BOOL TScenarioPropsProloguePageBase::OnInitDialog()
{
    GetDlgItem(IDC_MOVIE_STATIC)->SetWindowText(SScenarioPropsProloguePageText::kMoviesStaticStr);
    GetDlgItem(IDC_MUSIC_LIST_STATIC)->SetWindowText(SScenarioPropsProloguePageText::kSoundtrackStaticStr);
    GetDlgItem(IDC_MESSAGE_STATIC)->SetWindowText(SScenarioPropsProloguePageText::kMessageStaticStr);
    _m_bModified = false;
    CPropertyPage::OnInitDialog();
    _m_hasPrologueCheck.SetWindowText(getCheckText());
    CRect rect;
    _m_previewStatic.GetClientRect(&rect);
    {
        CClientDC dc(&_m_previewStatic);
        _m_previewBitmap.CreateCompatibleBitmap(&dc, rect.Width(), rect.Height());
    }
    _m_previewStatic.SetBitmap(_m_previewBitmap);
    unsigned int numMovies = _m_campaignVersion >= eCampaignVersionShadowOfDeath
        ? CAMPAIGN_MOVIE_COUNT : CAMPAIGN_MOVIE_COUNT_AB;
    unsigned int movie;
    for (movie = 0; movie < numMovies; movie++)
        _m_movieCombo.SetItemData(_m_movieCombo.AddString(g_campaignMovieTraits[movie].m_name), movie);
    unsigned int numMusic = _m_campaignVersion >= eCampaignVersionShadowOfDeath ? CAMPAIGN_MUSIC_CUE_COUNT
                                                                                 : CAMPAIGN_MUSIC_CUE_COUNT - 1;
    for (unsigned int music = 0; music < numMusic; music++)
        _m_musicList.SetItemData(_m_musicList.AddString(g_campaignMusicTraits[music].m_track), music);
    _m_bInitialized = true;
    if (_m_newScenario.getMap() != NULL)
        _showPrologue(getPrologue(_m_newScenario));
    else
        EnableWindow(FALSE);
    return TRUE;
}

void TScenarioPropsProloguePageBase::OnOK()
{
    CPropertyPage::OnOK();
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
    if (_m_hasPrologueCheck.GetCheck()) {
        TScenarioPrologue prologue;
        _showPrologue(&prologue);
    } else {
        _showPrologue(NULL);
    }
}

// Show the chosen movie's preview, drawing it the first time.
void TScenarioPropsProloguePageBase::OnSelChangeMovieCombo()
{
    static std::auto_ptr<T16bppDIBSection> apPreviews[CAMPAIGN_MOVIE_COUNT];
    int movie = _m_movieCombo.GetItemData(_m_movieCombo.GetCurSel());
    if (apPreviews[movie].get() == NULL) {
        TResourcePtr<Bitmap16Bit> pImage(ResourceManager::GetBitmap16(g_campaignMovieTraits[movie].m_imageName));
        if (pImage.get() == NULL)
            throw TRuntimeError();
        apPreviews[movie] = std::auto_ptr<T16bppDIBSection>(new T16bppDIBSection(pImage->GetWidth(), pImage->GetHeight()));
        if (apPreviews[movie].get() == NULL)
            throw TAllocationFailure();
        pImage->Draw(0, 0, pImage->GetWidth(), pImage->GetHeight(), apPreviews[movie]->getPixels(), 0, 0,
                     apPreviews[movie]->getWidth(), apPreviews[movie]->getHeight(), apPreviews[movie]->getPitch(), false);
    }
    _m_previewStatic.SetBitmap(NULL);
    {
        BITMAP bm;
        _m_previewBitmap.GetBitmap(&bm);
        CDC sourceDC;
        CDC destDC;
        {
            CClientDC clientDC(&_m_previewStatic);
            sourceDC.CreateCompatibleDC(&clientDC);
            destDC.CreateCompatibleDC(&clientDC);
        }
        TGDIObjectSelector<CBitmap> sourceSelector(&sourceDC, apPreviews[movie].get());
        TGDIObjectSelector<CBitmap> destSelector(&destDC, &_m_previewBitmap);
        int oldMode = destDC.SetStretchBltMode(COLORONCOLOR);
        destDC.StretchBlt(0, 0, bm.bmWidth, bm.bmHeight, &sourceDC, 0, 0, apPreviews[movie]->getWidth(),
                          apPreviews[movie]->getHeight(), SRCCOPY);
        destDC.SetStretchBltMode(oldMode);
    }
    _m_previewStatic.SetBitmap(_m_previewBitmap);
}

TScenarioPropsProloguePage::TScenarioPropsProloguePage(const TScenario& oldScenario, TScenario& newScenario,
                                                       int campaignVersion)
    : TScenarioPropsProloguePageBase(oldScenario, newScenario, campaignVersion, kProloguePageTitleStr,
                                     IDD_SCENARIO_PROPS_PROLOGUE)
{
}

CString TScenarioPropsProloguePage::getCheckText() const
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
                                                       int campaignVersion)
    : TScenarioPropsProloguePageBase(oldScenario, newScenario, campaignVersion, kEpiloguePageTitleStr,
                                     IDD_SCENARIO_PROPS_EPILOGUE)
{
}

CString TScenarioPropsEpiloguePage::getCheckText() const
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
