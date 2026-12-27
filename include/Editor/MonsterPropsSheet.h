// The monster property sheet: the general and treasure pages over the
// monster itself, which run() updates from the pages that changed.
#ifndef HOMM3_EDITOR_MONSTERPROPSSHEET_H
#define HOMM3_EDITOR_MONSTERPROPSSHEET_H

#include "fixed_ints.h"
#include "gameversion.h"
#include "Dialogs/Dialog.h"
#include "Editor/MonsterPropsGeneralPage.h"
#include "Editor/MonsterPropsTreasurePage.h"

class TMonster;

class TMonsterPropsSheet : public dialogs::Sheet {
public:
    TMonsterPropsSheet(TMonster* pMonster, EGameVersion mapVersion);

    i32 run() override;
    bool wasModified() const;

private:
    TMonster* _m_pMonster;
    TMonsterPropsGeneralPage _m_generalPage;
    TMonsterPropsTreasurePage _m_treasurePage;
};

#endif
