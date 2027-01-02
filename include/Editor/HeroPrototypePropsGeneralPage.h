// The general page of the hero prototype sheet: the hero's name,
// experience, portrait and gender, and the players on the map who may hire
// the hero. It tells its sheet to hold OK off while the name is blank or
// no player may hire the hero.
#ifndef HOMM3_EDITOR_HEROPROTOTYPEPROPSGENERALPAGE_H
#define HOMM3_EDITOR_HEROPROTOTYPEPROPSGENERALPAGE_H

#include "Platform/Utf8.h"
#include <vector>

#include "fixed_ints.h"
#include "Dialogs/Dialog.h"
#include "Editor/Hero.h"
#include "Editor/Player.h"
#include "Editor/resource.h"

class THeroPrototypePropsGeneralPage : public dialogs::Page {
public:
    // The sheet, told when its OK button may be pressed.
    class TParentSheet {
    public:
        virtual void onEnableOK() = 0;
        virtual void onDisableOK() = 0;
    };

    THeroPrototypePropsGeneralPage(TParentSheet* pParentSheet, THeroID heroID, THeroPrototype* pNewPrototype,
                                   const TPlayerMask& playersPresent);

    bool wasModified() const { return _m_bModified; }

    enum { IDD = IDD_HERO_PROTOTYPE_PROPS_GENERAL, s_kMaxExperience = THero::s_kMaxExperience };
    dialogs::Spin& _m_portraitSpin = get<dialogs::Spin>(IDC_PORTRAIT_SPIN);
    dialogs::Picture& _m_portraitStatic = get<dialogs::Picture>(IDC_PORTRAIT);
    dialogs::Edit& _m_nameEdit = get<dialogs::Edit>(IDC_NAME_EDIT);
    dialogs::Combo& _m_experienceCombo = get<dialogs::Combo>(IDC_EXPERIENCE_COMBO);
    utf8::Text _m_className;
    i32 _m_gender;

    void onInit() override;
    void onOK() override;

protected:
    void OnChangeNameEdit();
    bool OnDeltaposPortraitSpin(i32 position, i32 step);
    void OnPlayer1Check();
    void OnPlayer2Check();
    void OnPlayer3Check();
    void OnPlayer4Check();
    void OnPlayer5Check();
    void OnPlayer6Check();
    void OnPlayer7Check();
    void OnPlayer8Check();

private:
    void _setPortrait();
    void _onPlayerCheck(TPlayer player);

    TParentSheet* _m_pParentSheet;
    THeroID _m_heroID;
    THeroPrototype* _m_pNewPrototype;
    TPlayerMask _m_playersPresent;
    bool _m_bModified;
    bool _m_bNameBlank;
    i32 _m_portrait;
    TPlayerMask _m_availability;
    i32 _m_numAvailable;
    std::vector<dialogs::Button*> _m_aPlayerCheck;
};

#endif
