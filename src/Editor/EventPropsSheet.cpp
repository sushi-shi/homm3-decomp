// The event property sheet. Its caption names the object type; after it
// closes, run() stores what each page's OK changed, the contents page's
// whole contents at once.
#include "Editor/common.h"

#include "objnames.h"
#include "Editor/Event.h"
#include "Editor/EventPropsSheet.h"
#include "Editor/FormattedStdString.h"
#include "Editor/MapEditorText.h"

TEventPropsSheet::TEventPropsSheet(TEvent* pEvent, const TPlayerMask& playersPresent, EGameVersion mapVersion)
    : Sheet(TFormattedStdString(kObjectPropertiesCaptionFmtStr, akAdvObjectTypeTraits[EVENT].m_name)),
      _m_pEvent(pEvent),
      _m_generalPage(_m_pEvent, playersPresent, mapVersion),
      _m_guardiansPage(_m_pEvent, mapVersion),
      _m_contentsPage(_m_pEvent, mapVersion)
{
    addPage(_m_generalPage);
    addPage(_m_guardiansPage);
    addPage(_m_contentsPage);
}

bool TEventPropsSheet::wasModified() const
{
    return _m_generalPage.wasModified() || _m_guardiansPage.wasModified() || _m_contentsPage.wasModified();
}

i32 TEventPropsSheet::run()
{
    i32 result = Sheet::run();
    if (_m_generalPage.wasModified()) {
        _m_pEvent->setMessage(_m_generalPage.getMessage());
        for (u32 player = 0; player < kNumPlayers; player++)
            _m_pEvent->setBAllowPlayer(TPlayer(player), _m_generalPage.getBAllowPlayer(TPlayer(player)));
        _m_pEvent->setBAllowComputer(_m_generalPage.getBAllowComputer());
        _m_pEvent->setBCancelAfterVisit(_m_generalPage.getBCancelAfterVisit());
    }
    if (_m_guardiansPage.wasModified()) {
        _m_pEvent->setBCustomGuardians(_m_guardiansPage.getBCustomGuardians());
        _m_pEvent->setGuardians(_m_guardiansPage.getGuardians());
    }
    if (_m_contentsPage.wasModified()) {
        _m_pEvent->getPContents()->setExperienceBonus(_m_contentsPage.getExperienceBonus());
        _m_pEvent->getPContents()->setManaBonus(_m_contentsPage.getManaBonus());
        _m_pEvent->getPContents()->setMoraleBonus(_m_contentsPage.getMoraleBonus());
        _m_pEvent->getPContents()->setLuckBonus(_m_contentsPage.getLuckBonus());
        _m_pEvent->getPContents()->setResourceQuantities(_m_contentsPage.getResourceQuantities());
        _m_pEvent->getPContents()->setPrimarySkillBonuses(_m_contentsPage.getPrimarySkillBonuses());
        _m_pEvent->getPContents()->setSecondarySkills(_m_contentsPage.getSecondarySkills());
        _m_pEvent->getPContents()->setArtifacts(_m_contentsPage.getArtifacts());
        _m_pEvent->getPContents()->setSpells(_m_contentsPage.getSpells());
        _m_pEvent->getPContents()->setCreatureStacks(_m_contentsPage.getCreatureStacks());
    }
    return result;
}
