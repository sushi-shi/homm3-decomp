// The general page of the map specifications' hero customization sheet.
// It shows one of the 163 portraits; a player may hire the hero only
// when on the map.
#include "Editor/common.h"

#include <stdio.h>

#include <string>

#include "herotraits.h"
#include "Editor/Digits.h"
#include "Editor/FormattedStdString.h"
#include "Editor/HeroPortrait.h"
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

THeroPrototypePropsGeneralPage::THeroPrototypePropsGeneralPage(TParentSheet* pParentSheet, THeroID heroID,
                                                               THeroPrototype* pNewPrototype,
                                                               const TPlayerMask& playersPresent)
    : Page(THeroPrototypePropsGeneralPage::IDD),
      _m_pParentSheet(pParentSheet),
      _m_heroID(heroID),
      _m_pNewPrototype(pNewPrototype),
      _m_playersPresent(playersPresent),
      _m_bModified(false)
{
    _m_gender = -1;
    setText(SHeroPrototypePropsGeneralPageText::kCaptionStr);
    for (i32 player : akPlayerCheckIDs)
        _m_aPlayerCheck.push_back(&get<dialogs::Button>(player));
    bindText(IDC_CLASS_NAME_STATIC, _m_className);
    bindRadio(IDC_MALE_RADIO, _m_gender);
    onChange(IDC_NAME_EDIT, &THeroPrototypePropsGeneralPage::OnChangeNameEdit);
    onStep(IDC_PORTRAIT_SPIN, &THeroPrototypePropsGeneralPage::OnDeltaposPortraitSpin);
    onClick(IDC_EVENT_PLAYER1_CHECK, &THeroPrototypePropsGeneralPage::OnPlayer1Check);
    onClick(IDC_EVENT_PLAYER2_CHECK, &THeroPrototypePropsGeneralPage::OnPlayer2Check);
    onClick(IDC_EVENT_PLAYER3_CHECK, &THeroPrototypePropsGeneralPage::OnPlayer3Check);
    onClick(IDC_EVENT_PLAYER4_CHECK, &THeroPrototypePropsGeneralPage::OnPlayer4Check);
    onClick(IDC_EVENT_PLAYER5_CHECK, &THeroPrototypePropsGeneralPage::OnPlayer5Check);
    onClick(IDC_EVENT_PLAYER6_CHECK, &THeroPrototypePropsGeneralPage::OnPlayer6Check);
    onClick(IDC_EVENT_PLAYER7_CHECK, &THeroPrototypePropsGeneralPage::OnPlayer7Check);
    onClick(IDC_EVENT_PLAYER8_CHECK, &THeroPrototypePropsGeneralPage::OnPlayer8Check);
}

void THeroPrototypePropsGeneralPage::_setPortrait()
{
    _m_portraitStatic.setImage(heroPortrait(_m_portrait));
}

// Keep the count of players who may hire the hero; the sheet's OK is held
// off while it is 0.
void THeroPrototypePropsGeneralPage::_onPlayerCheck(TPlayer player)
{
    if (_m_aPlayerCheck[player]->check()) {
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

namespace {
// The experience of each of the first twelve levels, the combo's choices.
const i32 akLevelExperience[] = { 0, 1000, 2000, 3200, 4500, 6000, 7700, 9000, 11000, 13200, 15500, 18500 };
}

// Show the prototype: its class's name, name, experience (the first twelve
// levels' experience offered, digits only), portrait and gender. Only
// the players present on the map can be checked.
//
// Retail bug: the hire count starts without telling the sheet. A prototype
// that no present player may hire opens with OK enabled, and checking a
// player then takes the sheet's disable count below zero, so clearing that
// check again leaves OK enabled with no player who may hire the hero.
void THeroPrototypePropsGeneralPage::onInit()
{
    control(IDC_CLASS_STATIC).setText(SHeroPropsGeneralPageText::kClassStaticStr);
    control(IDC_NAME_STATIC).setText(SHeroPropsGeneralPageText::kNameStaticStr);
    control(IDC_EXPERIENCE_STATIC).setText(SHeroPropsGeneralPageText::kExperienceStaticStr);
    control(IDC_PORTRAIT_STATIC).setText(SHeroPropsGeneralPageText::kPortraitStaticStr);
    control(IDC_GENDER_STATIC).setText(SHeroPropsGeneralPageText::kGenderStaticStr);
    control(IDC_MALE_RADIO).setText(SHeroPropsGeneralPageText::kMaleRadioStr);
    control(IDC_FEMALE_RADIO).setText(SHeroPropsGeneralPageText::kFemaleRadioStr);
    control(IDC_MAY_BE_HIRED_BY_STATIC).setText(SHeroPrototypePropsGeneralPageText::kMayBeHiredByStaticStr);
    control(IDC_EVENT_PLAYER1_CHECK).setText(
        TFormattedStdString(SHeroPrototypePropsGeneralPageText::kPlayerCheckFmtStr, 1));
    control(IDC_EVENT_PLAYER2_CHECK).setText(
        TFormattedStdString(SHeroPrototypePropsGeneralPageText::kPlayerCheckFmtStr, 2));
    control(IDC_EVENT_PLAYER3_CHECK).setText(
        TFormattedStdString(SHeroPrototypePropsGeneralPageText::kPlayerCheckFmtStr, 3));
    control(IDC_EVENT_PLAYER4_CHECK).setText(
        TFormattedStdString(SHeroPrototypePropsGeneralPageText::kPlayerCheckFmtStr, 4));
    control(IDC_EVENT_PLAYER5_CHECK).setText(
        TFormattedStdString(SHeroPrototypePropsGeneralPageText::kPlayerCheckFmtStr, 5));
    control(IDC_EVENT_PLAYER6_CHECK).setText(
        TFormattedStdString(SHeroPrototypePropsGeneralPageText::kPlayerCheckFmtStr, 6));
    control(IDC_EVENT_PLAYER7_CHECK).setText(
        TFormattedStdString(SHeroPrototypePropsGeneralPageText::kPlayerCheckFmtStr, 7));
    control(IDC_EVENT_PLAYER8_CHECK).setText(
        TFormattedStdString(SHeroPrototypePropsGeneralPageText::kPlayerCheckFmtStr, 8));
    _m_bModified = false;
    _m_className = THero::s_akClassTraits[THero::s_akTraits[_m_heroID].m_class].m_name;
    _m_portrait = _m_pNewPrototype->getPortrait();
    _m_gender = _m_pNewPrototype->getSex();
    _m_availability = _m_pNewPrototype->getAvailability();
    Page::onInit();
    _m_bNameBlank = false;
    _m_nameEdit.setLimit(THeroPrototype::s_kMaxNameLen);
    _m_nameEdit.setText(_m_pNewPrototype->getName());
    for (const i32* pExperience = akLevelExperience;
         pExperience < akLevelExperience + sizeof(akLevelExperience) / sizeof(akLevelExperience[0]);
         pExperience++)
        _m_experienceCombo.add(std::to_string(*pExperience));
    _m_experienceCombo.setDigitsOnly(true);
    _m_experienceCombo.setLimit(TDigits<s_kMaxExperience>::getDigits());
    _m_experienceCombo.setText(std::to_string(_m_pNewPrototype->getExperience()));
    widenPortrait(_m_portraitStatic, _m_portraitSpin);
    _setPortrait();
    _m_portraitSpin.setRange(0, kNumHeroPortraits - 1);
    _m_portraitSpin.setLongestStep(1);
    _m_portraitSpin.setPosition(_m_portrait);
    _m_numAvailable = 0;
    for (i32 player = 0; player < kNumPlayers; player++) {
        if (_m_playersPresent[player]) {
            if (_m_availability[player]) {
                _m_numAvailable++;
                _m_aPlayerCheck[player]->setCheck(1);
            }
        } else
            _m_aPlayerCheck[player]->enable(false);
    }
#if HOMM3_FIX_BUGS
    // On a map without players there is nobody to check.
    if (_m_numAvailable == 0 && _m_playersPresent.any())
        _m_pParentSheet->onDisableOK();
#endif
}

void THeroPrototypePropsGeneralPage::onOK()
{
    {
        std::string name = _m_nameEdit.text();
        if (name != _m_pNewPrototype->getName()) {
            _m_bModified = true;
            _m_pNewPrototype->setName(name);
        }
    }
    {
        i32 experience = 0;
        std::string text = _m_experienceCombo.text();
        sscanf(text.c_str(), "%d", &experience);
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
    if (_isspace(_m_nameEdit.text())) {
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
bool THeroPrototypePropsGeneralPage::OnDeltaposPortraitSpin(i32 position, i32 step)
{
    i32 portrait = position + step;
    if (portrait < 0 || portrait >= kNumHeroPortraits)
        return false;
    _m_portrait = portrait;
    _setPortrait();
    return true;
}
