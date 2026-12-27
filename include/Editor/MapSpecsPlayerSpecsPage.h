// The player page of the map specifications sheet: per present player, who
// may play it, the computer's behaviour, the main town and whether a hero is
// generated there, and (Shadow of Death maps) the town types the player may
// start with. Customized town types need at least one type, so the page has
// the sheet disable its OK button while none is checked.
#ifndef HOMM3_EDITOR_MAPSPECSPLAYERSPECSPAGE_H
#define HOMM3_EDITOR_MAPSPECSPLAYERSPECSPAGE_H

#include <bitset>
#include <vector>

#include "fixed_ints.h"
#include "Dialogs/Dialog.h"
#include "Editor/GameMap.h"
#include "Editor/MapObjectRef.h"
#include "Editor/Player.h"
#include "Editor/resource.h"

class TMapSpecsPlayerSpecsPage : public dialogs::Page {
public:
    // The sheet, told when its OK button may be pressed.
    class TParentSheet {
    public:
        virtual void onEnableOK() = 0;
        virtual void onDisableOK() = 0;
    };

    TMapSpecsPlayerSpecsPage(TParentSheet* pParentSheet, const TGameMap& oldMap, TGameMap& newMap);

    bool wasModified() const { return _m_bModified; }

    enum { IDD = IDD_MAP_SPECS_PLAYER_SPECS };
    dialogs::Button& _m_customizeCheck = get<dialogs::Button>(IDC_CUSTOMIZE_CHECK);
    dialogs::Button& _m_randomTownCheck = get<dialogs::Button>(IDC_RANDOM_TOWN_CHECK);
    dialogs::Button& _m_hasMainTownCheck = get<dialogs::Button>(IDC_HAS_MAIN_TOWN_CHECK);
    dialogs::Combo& _m_behaviorCombo = get<dialogs::Combo>(IDC_BEHAVIOR_COMBO);
    dialogs::Text& _m_behaviorStatic = get<dialogs::Text>(IDC_BEHAVIOR_STATIC);
    dialogs::Button& _m_computerPlayableCheck = get<dialogs::Button>(IDC_COMPUTER_PLAYABLE_CHECK);
    dialogs::Button& _m_humanPlayableCheck = get<dialogs::Button>(IDC_HUMAN_PLAYABLE_CHECK);
    dialogs::Combo& _m_mainTownCombo = get<dialogs::Combo>(IDC_MAIN_TOWN_COMBO);
    dialogs::Button& _m_generateHeroCheck = get<dialogs::Button>(IDC_GENERATE_HERO_CHECK);
    dialogs::Combo& _m_playerCombo = get<dialogs::Combo>(IDC_PLAYER_COMBO);

    void onInit() override;
    void onOK() override;

protected:
    void OnSelChangePlayerCombo();
    void OnGenerateHeroCheck();
    void OnHumanPlayableCheck();
    void OnComputerPlayableCheck();
    void OnHasMainTownCheck();
    void OnSelChangeMainTownCombo();
    void OnCustomizeCheck();
    void OnRandomTownCheck();

private:
    void _setPlayerInfo();
    void _retrievePlayerInfo();
    dialogs::Button& _townTypeCheck(u32 townType);
    void _onTownTypeCheck(u32 townType);
    void _enableCustomTownTypes(bool bCustom);

    TParentSheet* _m_pParentSheet;
    const TGameMap& _m_oldMap;
    TGameMap& _m_newMap;
    bool _m_bModified;
    // The players as edited on the page, written to the map on OK.
    TArray<TPlayerInfo, kNumPlayers> _m_intPlayers;
    TPlayer _m_curPlayer;
    u32 _m_numHumanPlayable;
    std::vector<TMapObjectRef> _m_aTownRef;
    TPlayerMask _m_abCanGenerateHero;
    bool _m_bCustomTownTypes;
    TPlayerInfo::TTownTypes _m_customTownTypes;
    TPlayerInfo::TTownTypes _m_defaultTownTypes;
    TPlayerInfo::TTownTypes _m_townTypes;
    u32 _m_numTownTypes;
};

#endif
