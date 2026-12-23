// The Quest Guard's properties dialog: the quest location dialog over a copy
// of the map, which DoModal assigns back when OK changed it. The guard's
// default messages are seerhut.txt's fifth column.
#ifndef HOMM3_EDITOR_QUESTGUARDPROPSDLG_H
#define HOMM3_EDITOR_QUESTGUARDPROPSDLG_H

#include <memory>

#include "fixed_ints.h"
#include "Editor/QuestLocationPropsDlg.h"
#include "Editor/resource.h"

class TGameMap;

class TQuestGuardPropsDlg : public TQuestLocationPropsDlg {
public:
    TQuestGuardPropsDlg(CWnd* pParent, TGameMap* pMap, bool bSecondLayer, u32 objID);
    virtual ~TQuestGuardPropsDlg();

    virtual i32 DoModal();

    enum { IDD = IDD_QUEST_GUARD_PROPS };

private:
    TGameMap* _m_pMap;
    std::auto_ptr<TGameMap> _m_pNewMap;
};

#endif
