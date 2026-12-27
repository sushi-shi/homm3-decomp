// The spell scroll property sheet. Its caption names the artifact object
// type.
#include "Editor/common.h"

#include "objnames.h"
#include "Editor/FormattedStdString.h"
#include "Editor/MapEditorText.h"
#include "Editor/ObjectSpecializations.h"
#include "Editor/SpellScrollPropsSheet.h"

TSpellScrollPropsSheet::TSpellScrollPropsSheet(TSpellScroll* pSpellScroll, EGameVersion mapVersion)
    : Sheet(TFormattedStdString(kObjectPropertiesCaptionFmtStr, akAdvObjectTypeTraits[ARTIFACT].m_name)),
      _m_pSpellScroll(pSpellScroll),
      _m_generalPage(_m_pSpellScroll, mapVersion),
      _m_guardiansPage(_m_pSpellScroll, mapVersion)
{
    addPage(_m_generalPage);
    addPage(_m_guardiansPage);
}

bool TSpellScrollPropsSheet::wasModified() const
{
    return _m_generalPage.wasModified() || _m_guardiansPage.wasModified();
}

// Copy each page that OK changed into the scroll.
i32 TSpellScrollPropsSheet::run()
{
    i32 result = Sheet::run();
    if (_m_generalPage.wasModified()) {
        _m_pSpellScroll->setMessage(_m_generalPage.getMessage());
        _m_pSpellScroll->setSpell(_m_generalPage.getSpell());
    }
    if (_m_guardiansPage.wasModified()) {
        _m_pSpellScroll->setBCustomGuardians(_m_guardiansPage.getBCustomGuardians());
        _m_pSpellScroll->setGuardians(_m_guardiansPage.getGuardians());
    }
    return result;
}
