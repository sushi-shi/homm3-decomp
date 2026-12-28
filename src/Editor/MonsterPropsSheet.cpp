// The monster property sheet, its caption formatted with the monster object
// type's name.
#include "Editor/common.h"

#include "objnames.h"
#include "Editor/FormattedStdString.h"
#include "Editor/MapEditorText.h"
#include "Editor/Monster.h"
#include "Editor/MonsterPropsSheet.h"

TMonsterPropsSheet::TMonsterPropsSheet(TMonster* pMonster, EGameVersion mapVersion)
    : Sheet(TFormattedStdString(kObjectPropertiesCaptionFmtStr, akAdvObjectTypeTraits[MONSTER].m_name)),
      _m_pMonster(pMonster),
      _m_generalPage(_m_pMonster, mapVersion),
      _m_treasurePage(_m_pMonster, mapVersion)
{
    addPage(_m_generalPage);
    addPage(_m_treasurePage);
}

bool TMonsterPropsSheet::wasModified() const
{
    return _m_generalPage.wasModified() || _m_treasurePage.wasModified();
}

// Copy each page that OK changed into the monster; a cancelled sheet changes
// nothing, as only OK marks a page modified.
i32 TMonsterPropsSheet::run()
{
    i32 result = Sheet::run();
    if (_m_generalPage.wasModified()) {
        _m_pMonster->setQuantity(_m_generalPage.getQuantity());
        _m_pMonster->setDisposition(TMonster::TDisposition(_m_generalPage.getDisposition()));
        _m_pMonster->setBNeverFlees(_m_generalPage.getBNeverFlees());
        _m_pMonster->setBNeverGrows(_m_generalPage.getBNeverGrows());
        _m_pMonster->setMessage(_m_generalPage.getMessage());
    }
    if (_m_treasurePage.wasModified()) {
        for (u32 type = 0; type < kNumGameResourceTypes; type++)
            _m_pMonster->setResourceQuantity(TGameResourceType(type),
                                             _m_treasurePage.getResourceQuantity(TGameResourceType(type)));
        _m_pMonster->setArtifact(_m_treasurePage.getArtifact());
    }
    return result;
}
