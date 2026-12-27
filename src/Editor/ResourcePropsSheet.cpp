// The resource property sheet, the artifact property sheet's twin.
#include "Editor/common.h"

#include "objnames.h"
#include "Editor/FormattedStdString.h"
#include "Editor/MapEditorText.h"
#include "Editor/ObjectSpecializations.h"
#include "Editor/ResourcePropsSheet.h"

TResourcePropsSheet::TResourcePropsSheet(TGameResource* pResource, EGameVersion mapVersion)
    : Sheet(TFormattedStdString(kObjectPropertiesCaptionFmtStr, akAdvObjectTypeTraits[RESOURCE].m_name)),
      _m_pResource(pResource),
      _m_generalPage(_m_pResource, mapVersion),
      _m_guardiansPage(_m_pResource, mapVersion)
{
    addPage(_m_generalPage);
    addPage(_m_guardiansPage);
}

bool TResourcePropsSheet::wasModified() const
{
    return _m_generalPage.wasModified() || _m_guardiansPage.wasModified();
}

// Copy each page that OK changed into the resource.
i32 TResourcePropsSheet::run()
{
    i32 result = Sheet::run();
    if (_m_generalPage.wasModified()) {
        _m_pResource->setQuantity(_m_generalPage.getQuantity());
        _m_pResource->setMessage(_m_generalPage.getMessage());
    }
    if (_m_guardiansPage.wasModified()) {
        _m_pResource->setBCustomGuardians(_m_guardiansPage.getBCustomGuardians());
        _m_pResource->setGuardians(_m_guardiansPage.getGuardians());
    }
    return result;
}
