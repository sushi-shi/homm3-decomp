// The special victory condition page of the map specifications sheet. As on
// the loss condition page, a radio per condition type shows that type's
// panel in the page's frame and the page visits the map's condition to
// select it.
//
//     +------------------------------+
//     | (o) None      ( ) Defeat a.. |
//     | ( ) Acquire.. ( ) Capture..  |
//     | ...           ...            |
//     | ---------------------------- |
//     | +--------------------------+ |
//     | | one of the twelve panels | |
//     | +--------------------------+ |
//     +------------------------------+
#ifndef HOMM3_EDITOR_MAPSPECSVICTORYCONDPAGE_H
#define HOMM3_EDITOR_MAPSPECSVICTORYCONDPAGE_H

#include <memory>
#include <vector>

#include "fixed_ints.h"
#include "Dialogs/Dialog.h"
#include "Editor/GameMap.h"
#include "Editor/MapObjectRef.h"
#include "Editor/VictoryCondition.h"
#include "Editor/resource.h"

// A panel of the page, defined in the page's source.
class TVictoryConditionDlg;

class TMapSpecsVictoryCondPage : public dialogs::Page, private TVictoryCondition::TVisitor {
public:
    TMapSpecsVictoryCondPage(const TGameMap& oldMap, TGameMap& newMap, const std::vector<TMapObjectRef>& townsOnMap,
                             const std::vector<TMapObjectRef>& heroesOnMap,
                             const std::vector<TMapObjectRef>& monstersOnMap);
    ~TMapSpecsVictoryCondPage() override;

    bool wasModified() const { return _m_bModified; }

    enum { IDD = IDD_MAP_SPECS_VICTORY_COND };
    i32 _m_victoryConditionType;

    void onInit() override;
    void onOK() override;

protected:
    void OnVictoryConditionRadio();

private:
    // The panels in the radios' order: none, then the condition kinds, so a
    // condition kind's radio and panel are its number plus one.
    enum {
        _s_kNumVictoryConditionTypes = kNumVictoryConditionTypes + 1
    };

    struct _TDialogs;

    void visit(const TVCAquireArtifact& vc) override;
    void visit(const TVCAccumulateCreature& vc) override;
    void visit(const TVCAccumulateResource& vc) override;
    void visit(const TVCUpgradeTown& vc) override;
    void visit(const TVCBuildHolyGrailStruct& vc) override;
    void visit(const TVCDefeatHero& vc) override;
    void visit(const TVCCaptureTown& vc) override;
    void visit(const TVCDefeatMonster& vc) override;
    void visit(const TVCFlagAllCreatureGenerators& vc) override;
    void visit(const TVCFlagAllMines& vc) override;
    void visit(const TVCTransportArtifact& vc) override;

    void _setVictoryConditionType(i32 victoryConditionType);

    const TGameMap& _m_oldMap;
    TGameMap& _m_newMap;
    bool _m_bTownsOnMap;
    bool _m_bHeroesOnMap;
    bool _m_bMonstersOnMap;
    bool _m_bModified;
    std::unique_ptr<_TDialogs> _m_pDialogs;
    TVictoryConditionDlg* _m_apDialog[_s_kNumVictoryConditionTypes];
};

#endif
