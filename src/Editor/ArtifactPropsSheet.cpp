// The artifact property sheet. Its caption names the object type; after it
// closes, run() stores what each page's OK changed.
#include "Editor/common.h"

#include <assert.h>

#include "objnames.h"
#include "Editor/ArtifactPropsSheet.h"
#include "Editor/FormattedStdString.h"
#include "Editor/MapEditorText.h"
#include "Editor/ObjectSpecializations.h"

TArtifactPropsSheet::TArtifactPropsSheet(TGameArtifact* pArtifact, EGameVersion mapVersion)
    : Sheet(TFormattedStdString(kObjectPropertiesCaptionFmtStr, akAdvObjectTypeTraits[ARTIFACT].m_name)),
      _m_pArtifact(pArtifact),
      _m_generalPage(_m_pArtifact, mapVersion),
      _m_guardiansPage(_m_pArtifact, mapVersion)
{
    assert(pArtifact != NULL);
    addPage(_m_generalPage);
    addPage(_m_guardiansPage);
}

bool TArtifactPropsSheet::wasModified() const
{
    return _m_generalPage.wasModified() || _m_guardiansPage.wasModified();
}

i32 TArtifactPropsSheet::run()
{
    i32 result = Sheet::run();
    if (_m_generalPage.wasModified())
        _m_pArtifact->setMessage(_m_generalPage.getMessage());
    if (_m_guardiansPage.wasModified()) {
        _m_pArtifact->setBCustomGuardians(_m_guardiansPage.getBCustomGuardians());
        _m_pArtifact->setGuardians(_m_guardiansPage.getGuardians());
    }
    return result;
}
