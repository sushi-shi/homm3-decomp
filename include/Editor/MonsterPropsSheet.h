// MonsterPropsSheet.h - the monster property sheet: the general and
// treasure pages over the monster itself, which DoModal updates from the
// pages that changed.
#ifndef HOMM3_EDITOR_MONSTERPROPSSHEET_H
#define HOMM3_EDITOR_MONSTERPROPSSHEET_H

#include <memory>

#include "gameversion.h"
#include "Editor/MonsterPropsGeneralPage.h"
#include "Editor/MonsterPropsTreasurePage.h"

class TMonster;

class TMonsterPropsSheet : public CPropertySheet {
public:
    TMonsterPropsSheet(CWnd* pParentWnd, TMonster* pMonster, EGameVersion mapVersion);
    virtual ~TMonsterPropsSheet();

    virtual int DoModal();
    bool wasModified() const;

protected:
    DECLARE_MESSAGE_MAP()

private:
    TMonster* _m_pMonster;
    std::auto_ptr<TMonsterPropsGeneralPage> _m_pGeneralPage;
    std::auto_ptr<TMonsterPropsTreasurePage> _m_pTreasurePage;
};

#endif
