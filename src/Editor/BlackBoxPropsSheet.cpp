// The black box property sheet. Its caption names the object type; after it
// closes, run() stores what each page's OK changed, the contents page's
// whole contents at once.
#include "Editor/common.h"

#include "objnames.h"
#include "Editor/BlackBox.h"
#include "Editor/BlackBoxPropsSheet.h"
#include "Editor/FormattedStdString.h"
#include "Editor/MapEditorText.h"

TBlackBoxPropsSheet::TBlackBoxPropsSheet(TBlackBox* pBlackBox, EGameVersion mapVersion)
    : Sheet(TFormattedStdString(kObjectPropertiesCaptionFmtStr, akAdvObjectTypeTraits[BLACK_BOX].m_name)),
      _m_pBlackBox(pBlackBox),
      _m_generalPage(_m_pBlackBox, mapVersion),
      _m_guardiansPage(_m_pBlackBox, mapVersion),
      _m_contentsPage(_m_pBlackBox, mapVersion)
{
    addPage(_m_generalPage);
    addPage(_m_guardiansPage);
    addPage(_m_contentsPage);
}

bool TBlackBoxPropsSheet::wasModified() const
{
    return _m_generalPage.wasModified() || _m_guardiansPage.wasModified() || _m_contentsPage.wasModified();
}

i32 TBlackBoxPropsSheet::run()
{
    i32 result = Sheet::run();
    if (_m_generalPage.wasModified())
        _m_pBlackBox->setMessage(_m_generalPage.getMessage());
    if (_m_guardiansPage.wasModified()) {
        _m_pBlackBox->setBCustomGuardians(_m_guardiansPage.getBCustomGuardians());
        _m_pBlackBox->setGuardians(_m_guardiansPage.getGuardians());
    }
    if (_m_contentsPage.wasModified()) {
        _m_pBlackBox->getPContents()->setExperienceBonus(_m_contentsPage.getExperienceBonus());
        _m_pBlackBox->getPContents()->setManaBonus(_m_contentsPage.getManaBonus());
        _m_pBlackBox->getPContents()->setMoraleBonus(_m_contentsPage.getMoraleBonus());
        _m_pBlackBox->getPContents()->setLuckBonus(_m_contentsPage.getLuckBonus());
        _m_pBlackBox->getPContents()->setResourceQuantities(_m_contentsPage.getResourceQuantities());
        _m_pBlackBox->getPContents()->setPrimarySkillBonuses(_m_contentsPage.getPrimarySkillBonuses());
        _m_pBlackBox->getPContents()->setSecondarySkills(_m_contentsPage.getSecondarySkills());
        _m_pBlackBox->getPContents()->setArtifacts(_m_contentsPage.getArtifacts());
        _m_pBlackBox->getPContents()->setSpells(_m_contentsPage.getSpells());
        _m_pBlackBox->getPContents()->setCreatureStacks(_m_contentsPage.getCreatureStacks());
    }
    return result;
}
