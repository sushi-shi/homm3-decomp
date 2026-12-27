// The special loss condition page of the map specifications sheet. A radio
// per condition type shows that type's panel in the page's frame; each
// panel (a TLossConditionDlg) builds its condition. The page visits the
// map's condition to select its type and fill its panel.
//
//     +------------------------------+
//     | (o) None                     |
//     | ( ) Lose a specific town     |
//     | ( ) Lose a specific hero     |
//     | ( ) Time expires             |
//     | ---------------------------- |
//     | +--------------------------+ |
//     | | one of the four panels   | |
//     | +--------------------------+ |
//     +------------------------------+
#ifndef HOMM3_EDITOR_MAPSPECSLOSSCONDPAGE_H
#define HOMM3_EDITOR_MAPSPECSLOSSCONDPAGE_H

#include <memory>
#include <vector>

#include "fixed_ints.h"
#include "Dialogs/Dialog.h"
#include "Editor/GameMap.h"
#include "Editor/MapObjectRef.h"
#include "Editor/VictoryCondition.h"
#include "Editor/resource.h"

// A panel of the loss condition page: the page calls its onOK and takes the
// condition it built.
class TLossConditionDlg : public dialogs::Dialog {
public:
    using Dialog::Dialog;

    virtual std::auto_ptr<TLossCondition> getLossCondition() const = 0;
};

class TMapSpecsLossCondPage : public dialogs::Page, private TLossCondition::TVisitor {
public:
    TMapSpecsLossCondPage(const TGameMap& oldMap, TGameMap& newMap, const std::vector<TMapObjectRef>& townsOnMap,
                          const std::vector<TMapObjectRef>& heroesOnMap);
    ~TMapSpecsLossCondPage() override;

    bool wasModified() const { return _m_bModified; }

    enum { IDD = IDD_MAP_SPECS_LOSS_COND };
    i32 _m_lossConditionType;

    void onInit() override;
    void onOK() override;

protected:
    void OnLossConditionRadio();

private:
    enum {
        _s_kNone,
        _s_kLoseTown,
        _s_kLoseHero,
        _s_kTimeExpires,
        _s_kNumLossConditionTypes
    };

    struct _TDialogs;

    void visit(const TLCLoseTown& lc) override;
    void visit(const TLCLoseHero& lc) override;
    void visit(const TLCTimeExpires& lc) override;

    void _setLossConditionType(i32 lossConditionType);

    const TGameMap& _m_oldMap;
    TGameMap& _m_newMap;
    bool _m_bTownsOnMap;
    bool _m_bHeroesOnMap;
    bool _m_bModified;
    std::unique_ptr<_TDialogs> _m_pDialogs;
    TLossConditionDlg* _m_apDialog[_s_kNumLossConditionTypes];
};

#endif
