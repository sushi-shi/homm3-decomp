// The general page of the map specifications' hero customization sheet.
// It renders the 163 portraits once and stretches the shown one into a
// bitmap sized to the portrait control; a player may hire the hero only
// when on the map.
#include "Editor/stdafx.h"
#include "Editor/common.h"

#include <ctype.h>
#include <stdio.h>

#include <string>

#include "bitmap816.h"
#include "exceptions.h"
#include "herotraits.h"
#include "resourcemanager.h"
#include "resourceptr.h"
#include "Editor/Digits.h"
#include "Editor/FormattedString.h"
#include "Editor/GDIObjectSelector.h"
#include "Editor/HeroPrototypePropsGeneralPage.h"
#include "Editor/MapEditorText.h"
#include "Editor/StringUtil.h"

namespace {
// Each player's "may hire" check.
const i32 akPlayerCheckIDs[kNumPlayers] = {
    IDC_EVENT_PLAYER1_CHECK, IDC_EVENT_PLAYER2_CHECK, IDC_EVENT_PLAYER3_CHECK, IDC_EVENT_PLAYER4_CHECK,
    IDC_EVENT_PLAYER5_CHECK, IDC_EVENT_PLAYER6_CHECK, IDC_EVENT_PLAYER7_CHECK, IDC_EVENT_PLAYER8_CHECK
};
}

void THeroPrototypePropsGeneralPage::OnPlayer1Check()
{
    _onPlayerCheck(TPlayer(0));
}

void THeroPrototypePropsGeneralPage::OnPlayer2Check()
{
    _onPlayerCheck(TPlayer(1));
}

void THeroPrototypePropsGeneralPage::OnPlayer3Check()
{
    _onPlayerCheck(TPlayer(2));
}

void THeroPrototypePropsGeneralPage::OnPlayer4Check()
{
    _onPlayerCheck(TPlayer(3));
}

void THeroPrototypePropsGeneralPage::OnPlayer5Check()
{
    _onPlayerCheck(TPlayer(4));
}

void THeroPrototypePropsGeneralPage::OnPlayer6Check()
{
    _onPlayerCheck(TPlayer(5));
}

void THeroPrototypePropsGeneralPage::OnPlayer7Check()
{
    _onPlayerCheck(TPlayer(6));
}

void THeroPrototypePropsGeneralPage::OnPlayer8Check()
{
    _onPlayerCheck(TPlayer(7));
}

#include "terrain.h"

// Whether the text is empty or only white space.
//
// Retail bug: isspace receives each char sign-extended, so a character
// above 127 is looked up before the runtime's character table. A name or
// rumor made of such characters can then count as blank: with the image's
// data, for example, an e with a circumflex (0xea) reads as white space.
bool _isspace(const CString& text)
{
    u32 i = text.GetLength();
    while (i > 0) {
        if (!isspace(text.GetAt(--i)))
            return false;
    }
    return true;
}

// Render every hero's large portrait once into a 16-bit DIB section.
THeroPrototypePropsGeneralPage::THeroPrototypePropsGeneralPage(TParentSheet* pParentSheet, THeroID heroID,
                                                               THeroPrototype* pNewPrototype,
                                                               const TPlayerMask& playersPresent)
    : CPropertyPage(THeroPrototypePropsGeneralPage::IDD),
      _m_pParentSheet(pParentSheet),
      _m_heroID(heroID),
      _m_pNewPrototype(pNewPrototype),
      _m_playersPresent(playersPresent),
      _m_bModified(false)
{
    _m_className = _T("");
    _m_gender = -1;
    m_psp.pszTitle = m_strCaption = SHeroPrototypePropsGeneralPageText::kCaptionStr;
    m_psp.dwFlags |= PSP_USETITLE;
    _m_apPortrait = TAutoArrayPtr<std::auto_ptr<T16bppDIBSection> >(
        new std::auto_ptr<T16bppDIBSection>[kNumHeroPortraits]);
    if (!_m_apPortrait.get())
        throw TAllocationFailure();
    for (u32 portrait = 0; portrait < kNumHeroPortraits; portrait++) {
        TResourcePtr<Bitmap816> pBitmap(ResourceManager::GetBitmap816(akHeroTraits[portrait].m_large_portrait_name));
        if (!pBitmap.get())
            throw TRuntimeError();
        std::auto_ptr<T16bppDIBSection> pPortrait(new T16bppDIBSection(pBitmap->GetWidth(), pBitmap->GetHeight()));
        if (!pPortrait.get())
            throw TAllocationFailure();
        pBitmap->Draw(0, 0, pBitmap->GetWidth(), pBitmap->GetHeight(), pPortrait->getPixels(), 0, 0,
                      pPortrait->getWidth(), pPortrait->getHeight(), pPortrait->getPitch(), false);
        _m_apPortrait.get()[portrait] = pPortrait;
    }
}

THeroPrototypePropsGeneralPage::~THeroPrototypePropsGeneralPage()
{
}

// Stretch the current portrait into the portrait bitmap and show it. The
// bitmap is taken from the control while it is drawn.
void THeroPrototypePropsGeneralPage::_setPortrait()
{
    _m_portraitStatic.SetBitmap(NULL);
    {
        CClientDC dc(this);
        CDC memDC;
        memDC.CreateCompatibleDC(&dc);
        BITMAP bitmap;
        _m_portraitBitmap.GetBitmap(&bitmap);
        TGDIObjectSelector<CBitmap> bitmapSelector(&memDC, &_m_portraitBitmap);
        CDC portraitDC;
        portraitDC.CreateCompatibleDC(&dc);
        CBitmap* pPortrait = _m_apPortrait.get()[_m_portrait].get();
        BITMAP portraitBitmap;
        pPortrait->GetBitmap(&portraitBitmap);
        TGDIObjectSelector<CBitmap> portraitSelector(&portraitDC, pPortrait);
        i32 oldMode = memDC.SetStretchBltMode(COLORONCOLOR);
        memDC.StretchBlt(0, 0, bitmap.bmWidth, bitmap.bmHeight, &portraitDC, 0, 0, portraitBitmap.bmWidth,
                         portraitBitmap.bmHeight, SRCCOPY);
        memDC.SetStretchBltMode(oldMode);
    }
    _m_portraitStatic.SetBitmap(_m_portraitBitmap);
}

// Keep the count of players who may hire the hero; the sheet's OK is held
// off while it is 0.
void THeroPrototypePropsGeneralPage::_onPlayerCheck(TPlayer player)
{
    if (_m_aPlayerCheck[player].GetCheck()) {
        if (!_m_availability[player]) {
            if (_m_numAvailable++ == 0)
                _m_pParentSheet->onEnableOK();
            _m_availability.set(player, true);
        }
    } else if (_m_availability[player]) {
        if (--_m_numAvailable == 0)
            _m_pParentSheet->onDisableOK();
        _m_availability.set(player, false);
    }
}

void THeroPrototypePropsGeneralPage::DoDataExchange(CDataExchange* pDX)
{
    DDX_Control(pDX, IDC_PORTRAIT_SPIN, _m_portraitSpin);
    DDX_Control(pDX, IDC_PORTRAIT, _m_portraitStatic);
    DDX_Control(pDX, IDC_NAME_EDIT, _m_nameEdit);
    DDX_Control(pDX, IDC_EXPERIENCE_COMBO, _m_experienceCombo);
    DDX_Text(pDX, IDC_CLASS_NAME_STATIC, _m_className);
    DDX_Radio(pDX, IDC_MALE_RADIO, _m_gender);
    for (i32 player = 0; player < kNumPlayers; player++)
        DDX_Control(pDX, akPlayerCheckIDs[player], _m_aPlayerCheck[player]);
}

BEGIN_MESSAGE_MAP(THeroPrototypePropsGeneralPage, CPropertyPage)
    ON_EN_CHANGE(IDC_NAME_EDIT, OnChangeNameEdit)
    ON_NOTIFY(UDN_DELTAPOS, IDC_PORTRAIT_SPIN, OnDeltaposPortraitSpin)
    ON_BN_CLICKED(IDC_EVENT_PLAYER1_CHECK, OnPlayer1Check)
    ON_BN_CLICKED(IDC_EVENT_PLAYER2_CHECK, OnPlayer2Check)
    ON_BN_CLICKED(IDC_EVENT_PLAYER3_CHECK, OnPlayer3Check)
    ON_BN_CLICKED(IDC_EVENT_PLAYER4_CHECK, OnPlayer4Check)
    ON_BN_CLICKED(IDC_EVENT_PLAYER5_CHECK, OnPlayer5Check)
    ON_BN_CLICKED(IDC_EVENT_PLAYER6_CHECK, OnPlayer6Check)
    ON_BN_CLICKED(IDC_EVENT_PLAYER7_CHECK, OnPlayer7Check)
    ON_BN_CLICKED(IDC_EVENT_PLAYER8_CHECK, OnPlayer8Check)
END_MESSAGE_MAP()

namespace {
// The experience of each of the first twelve levels, the combo's choices.
const i32 akLevelExperience[] = { 0, 1000, 2000, 3200, 4500, 6000, 7700, 9000, 11000, 13200, 15500, 18500 };
}

// Show the prototype: its class's name, name, experience (the first twelve
// levels' experience offered, digits only), portrait and gender. The
// portrait control widens to the spin's left edge and bottom, as on the
// hero's general page, and its bitmap is made at the new client size. Only
// the players present on the map can be checked.
//
// Retail bug: the hire count starts without telling the sheet. A prototype
// that no present player may hire opens with OK enabled, and checking a
// player then takes the sheet's disable count below zero, so clearing that
// check again leaves OK enabled with no player who may hire the hero.
BOOL THeroPrototypePropsGeneralPage::OnInitDialog()
{
    GetDlgItem(IDC_CLASS_STATIC)->SetWindowText(SHeroPropsGeneralPageText::kClassStaticStr);
    GetDlgItem(IDC_NAME_STATIC)->SetWindowText(SHeroPropsGeneralPageText::kNameStaticStr);
    GetDlgItem(IDC_EXPERIENCE_STATIC)->SetWindowText(SHeroPropsGeneralPageText::kExperienceStaticStr);
    GetDlgItem(IDC_PORTRAIT_STATIC)->SetWindowText(SHeroPropsGeneralPageText::kPortraitStaticStr);
    GetDlgItem(IDC_GENDER_STATIC)->SetWindowText(SHeroPropsGeneralPageText::kGenderStaticStr);
    GetDlgItem(IDC_MALE_RADIO)->SetWindowText(SHeroPropsGeneralPageText::kMaleRadioStr);
    GetDlgItem(IDC_FEMALE_RADIO)->SetWindowText(SHeroPropsGeneralPageText::kFemaleRadioStr);
    GetDlgItem(IDC_MAY_BE_HIRED_BY_STATIC)->SetWindowText(SHeroPrototypePropsGeneralPageText::kMayBeHiredByStaticStr);
    GetDlgItem(IDC_EVENT_PLAYER1_CHECK)->SetWindowText(TFormattedString(SHeroPrototypePropsGeneralPageText::kPlayerCheckFmtStr, 1));
    GetDlgItem(IDC_EVENT_PLAYER2_CHECK)->SetWindowText(TFormattedString(SHeroPrototypePropsGeneralPageText::kPlayerCheckFmtStr, 2));
    GetDlgItem(IDC_EVENT_PLAYER3_CHECK)->SetWindowText(TFormattedString(SHeroPrototypePropsGeneralPageText::kPlayerCheckFmtStr, 3));
    GetDlgItem(IDC_EVENT_PLAYER4_CHECK)->SetWindowText(TFormattedString(SHeroPrototypePropsGeneralPageText::kPlayerCheckFmtStr, 4));
    GetDlgItem(IDC_EVENT_PLAYER5_CHECK)->SetWindowText(TFormattedString(SHeroPrototypePropsGeneralPageText::kPlayerCheckFmtStr, 5));
    GetDlgItem(IDC_EVENT_PLAYER6_CHECK)->SetWindowText(TFormattedString(SHeroPrototypePropsGeneralPageText::kPlayerCheckFmtStr, 6));
    GetDlgItem(IDC_EVENT_PLAYER7_CHECK)->SetWindowText(TFormattedString(SHeroPrototypePropsGeneralPageText::kPlayerCheckFmtStr, 7));
    GetDlgItem(IDC_EVENT_PLAYER8_CHECK)->SetWindowText(TFormattedString(SHeroPrototypePropsGeneralPageText::kPlayerCheckFmtStr, 8));
    _m_bModified = false;
    _m_className = THero::s_akClassTraits[THero::s_akTraits[_m_heroID].m_class].m_name;
    _m_portrait = _m_pNewPrototype->getPortrait();
    _m_gender = _m_pNewPrototype->getSex();
    _m_availability = _m_pNewPrototype->getAvailability();
    CPropertyPage::OnInitDialog();
    _m_bNameBlank = false;
    _m_nameEdit.LimitText(THeroPrototype::s_kMaxNameLen);
    _m_nameEdit.SetWindowText(_m_pNewPrototype->getName().c_str());
    for (const i32* pExperience = akLevelExperience;
         pExperience < akLevelExperience + sizeof(akLevelExperience) / sizeof(akLevelExperience[0]);
         pExperience++)
        _m_experienceCombo.AddString(TFormattedString("%d", *pExperience));
    _m_experienceCombo.GetWindow(GW_CHILD)->ModifyStyle(0, ES_NUMBER);
    _m_experienceCombo.LimitText(TDigits<s_kMaxExperience>::getDigits());
    _m_experienceCombo.SetWindowText(TFormattedString("%d", _m_pNewPrototype->getExperience()));
    {
        CRect rect;
        _m_portraitStatic.GetWindowRect(&rect);
        ScreenToClient(&rect);
        CRect spinRect;
        _m_portraitSpin.GetWindowRect(&spinRect);
        ScreenToClient(&spinRect);
        rect.right = spinRect.left;
        rect.bottom = spinRect.bottom;
        _m_portraitStatic.MoveWindow(&rect, FALSE);
        _m_portraitStatic.GetClientRect(&rect);
        CClientDC dc(this);
        _m_portraitBitmap.CreateCompatibleBitmap(&dc, rect.Width(), rect.Height());
    }
    _setPortrait();
    _m_portraitSpin.SetRange(0, kNumHeroPortraits - 1);
    UDACCEL accel = { 0, 1 };
    _m_portraitSpin.SetAccel(1, &accel);
    _m_portraitSpin.SetPos(_m_portrait);
    _m_numAvailable = 0;
    for (i32 player = 0; player < kNumPlayers; player++) {
        if (_m_playersPresent[player]) {
            if (_m_availability[player]) {
                _m_numAvailable++;
                _m_aPlayerCheck[player].SetCheck(BST_CHECKED);
            }
        } else
            _m_aPlayerCheck[player].EnableWindow(FALSE);
    }
#if HOMM3_FIX_BUGS
    // On a map without players there is nobody to check.
    if (_m_numAvailable == 0 && _m_playersPresent.any())
        _m_pParentSheet->onDisableOK();
#endif
    return TRUE;
}

void THeroPrototypePropsGeneralPage::OnOK()
{
    CPropertyPage::OnOK();
    {
        CString name;
        _m_nameEdit.GetWindowText(name);
        if (static_cast<LPCTSTR>(name) != _m_pNewPrototype->getName()) {
            _m_bModified = true;
            _m_pNewPrototype->setName(std::string(name));
        }
    }
    {
        i32 experience = 0;
        CString text;
        _m_experienceCombo.GetWindowText(text);
        sscanf(text, "%d", &experience);
        if (experience != _m_pNewPrototype->getExperience()) {
            _m_bModified = true;
            _m_pNewPrototype->setExperience(experience);
        }
    }
    if (_m_portrait != _m_pNewPrototype->getPortrait()) {
        _m_bModified = true;
        _m_pNewPrototype->setPortrait(_m_portrait);
    }
    if (_m_gender != _m_pNewPrototype->getSex()) {
        _m_bModified = true;
        _m_pNewPrototype->setSex(_m_gender);
    }
    if (_m_availability != _m_pNewPrototype->getAvailability()) {
        _m_bModified = true;
        _m_pNewPrototype->setAvailability(TPlayerMask(_m_availability));
    }
}

// Tell the sheet when the name turns blank or stops being blank.
void THeroPrototypePropsGeneralPage::OnChangeNameEdit()
{
    CString name;
    _m_nameEdit.GetWindowText(name);
    if (_isspace(name)) {
        if (!_m_bNameBlank) {
            _m_pParentSheet->onDisableOK();
            _m_bNameBlank = true;
        }
    } else if (_m_bNameBlank) {
        _m_pParentSheet->onEnableOK();
        _m_bNameBlank = false;
    }
}

// Show the portrait the spin moves to; a step out of range is refused.
void THeroPrototypePropsGeneralPage::OnDeltaposPortraitSpin(NMHDR* pNMHDR, LRESULT* pResult)
{
    NM_UPDOWN* pNMUpDown = (NM_UPDOWN*)pNMHDR;
    i32 portrait = pNMUpDown->iPos + pNMUpDown->iDelta;
    if (portrait >= 0 && portrait < kNumHeroPortraits) {
        _m_portrait = portrait;
        _setPortrait();
        *pResult = 0;
    } else
        *pResult = 1;
}
