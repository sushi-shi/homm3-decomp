// The general pages of the hero property sheets. Each page edits the hero
// in a copy of the map, found by its layer and id: a hero object or the
// visiting hero of a town. The common page holds the experience and the
// patrol radius; the random hero's page adds the owner. A specific hero's
// page adds the identity, name, portrait and gender and tells its sheet
// when the identity changes or the custom name turns blank; the specific
// hero page adds the owner and the class's name, the prison page the
// class.
#ifndef HOMM3_EDITOR_HEROPROPSGENERALPAGE_H
#define HOMM3_EDITOR_HEROPROPSGENERALPAGE_H

#include "Platform/Utf8.h"

#include "fixed_ints.h"
#include "gameversion.h"
#include "heroclass.h"
#include "herotraits.h"
#include "Dialogs/Dialog.h"
#include "Editor/Hero.h"
#include "Editor/resource.h"

class TGameMap;

class THeroPropsGeneralPage : public dialogs::Page {
public:
    THeroPropsGeneralPage(i32 nIDTemplate, const TGameMap& oldMap, TGameMap& newMap, bool bSecondLayer, u32 objID);

    bool wasModified() const { return _m_bModified; }

    void onInit() override;
    void onOK() override;

protected:
    // The largest experience the combo's edit takes, eight digits.
    enum { s_kMaxExperience = THero::s_kMaxExperience };

    // Shows the hero's default experience unless the page customizes it.
    void _setDefaultExperience(THeroID heroID);

    void OnCustomizeExperienceCheck();

private:
    const THero* _getOldHero() const;
    THero* _getNewHero();

    const TGameMap& _m_oldMap;
    TGameMap& _m_newMap;
    bool _m_bSecondLayer;
    u32 _m_objectID;
    const THero* _m_pOldHero;
    THero* _m_pNewHero;
    bool _m_bModified;
    i32 _m_experience;
    bool _m_bCustomExperience;
#if HOMM3_FIX_BUGS
    // The hero whose default experience the page shows.
    THeroID _m_shownHeroID;
#endif

public:
    dialogs::Combo& _m_experienceCombo = get<dialogs::Combo>(IDC_EXPERIENCE_COMBO);
    dialogs::Combo& _m_patrolCombo = get<dialogs::Combo>(IDC_PATROL_COMBO);
    dialogs::Button& _m_customizeExperienceCheck = get<dialogs::Button>(IDC_CUSTOMIZE_EXPERIENCE_CHECK);
};

class TRandomHeroPropsGeneralPage : public THeroPropsGeneralPage {
public:
    TRandomHeroPropsGeneralPage(const TGameMap& oldMap, TGameMap& newMap, bool bSecondLayer, u32 objID,
                                bool bAnyAvailableOwner);

    bool wasModified() const { return _m_bModified; }

    enum { IDD = IDD_RANDOM_HERO_PROPS_GENERAL };

    void onInit() override;
    void onOK() override;

private:
    const TRandomHero* _getOldHero() const;
    TRandomHero* _getNewHero();

    const TGameMap& _m_oldMap;
    TGameMap& _m_newMap;
    bool _m_bSecondLayer;
    u32 _m_objectID;
    bool _m_bAnyAvailableOwner;
    const TRandomHero* _m_pOldHero;
    TRandomHero* _m_pNewHero;
    bool _m_bModified;

public:
    dialogs::Combo& _m_ownerCombo = get<dialogs::Combo>(IDC_PLAYER_COMBO);
};

// The sheet of a specific hero's page: told when its OK button may be
// pressed and when the page picks another hero.
class TIdentifiedHeroPropsGeneralPageParentSheet {
public:
    virtual void onEnableOK() = 0;
    virtual void onDisableOK() = 0;
    virtual void onSetHeroID(THeroID heroID) = 0;
};

class TIdentifiedHeroPropsGeneralPage : public THeroPropsGeneralPage {
public:
    TIdentifiedHeroPropsGeneralPage(i32 nIDTemplate, TIdentifiedHeroPropsGeneralPageParentSheet* pParentSheet,
                                    const TGameMap& oldMap, TGameMap& newMap, bool bSecondLayer, u32 objID);

    // Picks the hero, listing the available heroes of its class first
    // when the class changes.
    void setHeroID(THeroID heroID);

    bool wasModified() const { return _m_bModified; }

    void onInit() override;
    void onOK() override;

protected:
    void OnSelChangeIdentityCombo();
    bool OnDeltaposPortraitSpin(i32 position, i32 step);
    void OnChangeNameEdit();
    void OnCustomizeNameCheck();
    void OnCustomizePortraitCheck();

private:
    // The portraits a map of the version may show.
    static i32 _getNumPortraits(EGameVersion version)
    {
        return version >= GAME_VERSION_SOD ? kNumHeroPortraits : version >= GAME_VERSION_AB ? 159 : 130;
    }

    const TIdentifiedHero* _getOldHero() const;
    TIdentifiedHero* _getNewHero();
    // A Restoration of Erathia map shows other portraits in place of 128
    // and 129; the callers test the version.
    static void _adjustPortrait(i32& portrait);
    void _onSetHeroID();
    void _setPortrait(i32 portrait);

    TIdentifiedHeroPropsGeneralPageParentSheet* _m_pParentSheet;
    const TGameMap& _m_oldMap;
    TGameMap& _m_newMap;
    bool _m_bSecondLayer;
    u32 _m_objectID;
    const TIdentifiedHero* _m_pOldHero;
    TIdentifiedHero* _m_pNewHero;
    bool _m_bModified;

public:
    dialogs::Combo& _m_identityCombo = get<dialogs::Combo>(IDC_IDENTITY_COMBO);
    dialogs::Edit& _m_nameEdit = get<dialogs::Edit>(IDC_NAME_EDIT);
    dialogs::Button& _m_customizeNameCheck = get<dialogs::Button>(IDC_CUSTOMIZE_NAME_CHECK);
    dialogs::Picture& _m_portraitStatic = get<dialogs::Picture>(IDC_PORTRAIT);
    dialogs::Spin& _m_portraitSpin = get<dialogs::Spin>(IDC_PORTRAIT_SPIN);
    dialogs::Button& _m_customizePortraitCheck = get<dialogs::Button>(IDC_CUSTOMIZE_PORTRAIT_CHECK);
    dialogs::Button& _m_defaultGenderRadio = get<dialogs::Button>(IDC_DEFAULT_GENDER_RADIO);
    dialogs::Button& _m_maleRadio = get<dialogs::Button>(IDC_MALE_RADIO);
    dialogs::Button& _m_femaleRadio = get<dialogs::Button>(IDC_FEMALE_RADIO);

private:
    THeroID _m_heroID;
    utf8::Text _m_name;
    i32 _m_portrait;
    bool _m_bNameIsSpace;
    i32 _m_gender;
};

class TNonRandomHeroPropsGeneralPage : public TIdentifiedHeroPropsGeneralPage {
public:
    TNonRandomHeroPropsGeneralPage(TIdentifiedHeroPropsGeneralPageParentSheet* pParentSheet, const TGameMap& oldMap,
                                   TGameMap& newMap, bool bSecondLayer, u32 objID, bool bAnyAvailableOwner);

    bool wasModified() const { return _m_bModified; }

    enum { IDD = IDD_HERO_PROPS_GENERAL };

    void onInit() override;
    void onOK() override;

private:
    const TNonRandomHero* _getOldHero() const;
    TNonRandomHero* _getNewHero();

    const TGameMap& _m_oldMap;
    TGameMap& _m_newMap;
    bool _m_bSecondLayer;
    u32 _m_objectID;
    bool _m_bAnyAvailableOwner;
    const TNonRandomHero* _m_pOldHero;
    TNonRandomHero* _m_pNewHero;
    bool _m_bModified;

public:
    dialogs::Combo& _m_ownerCombo = get<dialogs::Combo>(IDC_PLAYER_COMBO);
    utf8::Text _m_className;
};

class TPrisonPropsGeneralPage : public TIdentifiedHeroPropsGeneralPage {
public:
    TPrisonPropsGeneralPage(TIdentifiedHeroPropsGeneralPageParentSheet* pParentSheet, const TGameMap& oldMap,
                            TGameMap& newMap, bool bSecondLayer, u32 objID);

    bool wasModified() const { return _m_bModified; }

    enum { IDD = IDD_PRISON_PROPS_GENERAL };

    void onInit() override;
    void onOK() override;

protected:
    void OnSelChangeClassCombo();

private:
    const TPrison* _getOldPrison() const;
    TPrison* _getNewPrison();

    const TGameMap& _m_oldMap;
    TGameMap& _m_newMap;
    bool _m_bSecondLayer;
    u32 _m_objectID;
    const TPrison* _m_pOldPrison;
    TPrison* _m_pNewPrison;
    bool _m_bModified;

public:
    dialogs::Combo& _m_classCombo = get<dialogs::Combo>(IDC_CLASS_COMBO);

private:
    THeroClass _m_heroClass;
};

#endif
