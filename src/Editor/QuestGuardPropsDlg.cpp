// The Quest Guard's properties dialog.
#include "Editor/common.h"

#include "questtype.h"
#include "Editor/GameMap.h"
#include "Editor/QuestGuardPropsDlg.h"

TQuestGuardPropsDlg::TQuestGuardPropsDlg(TGameMap* pMap, bool bSecondLayer, u32 objID)
    : TQuestLocationPropsDlg(TQuestGuardPropsDlg::IDD, pMap, bSecondLayer, objID, kQuestGuardTextColumn),
      _m_pMap(pMap),
      _m_pNewMap(std::make_unique<TGameMap>(*pMap))
{
    _setNewMap(_m_pNewMap.get());
}

TQuestGuardPropsDlg::~TQuestGuardPropsDlg() = default;

i32 TQuestGuardPropsDlg::run()
{
    i32 result = TQuestLocationPropsDlg::run();
    if (result == IDOK && wasModified())
        *_m_pMap = *_m_pNewMap;
    return result;
}
