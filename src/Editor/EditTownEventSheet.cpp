// The town event property sheet. It shares the timed event sheet's caption;
// after it closes, run() stores what each page's OK changed into its copy of
// the event.
#include "Editor/common.h"

#include <assert.h>

#include "Editor/EditTownEventSheet.h"
#include "Editor/MapEditorText.h"
#include "Editor/ResourceQuantities.h"

TEditTownEventSheet::TEditTownEventSheet(const TPlayerMask& playersPresent, TTownType townType,
                                         EGameVersion mapVersion, const TTown::TTimedEvent& event)
    : Sheet(kEditTimedEventSheetCaptionStr),
      _m_event(event),
      _m_generalPage(this, _m_event, playersPresent, mapVersion),
      _m_resourcesPage(_m_event),
      _m_buildingsPage(_m_event, townType),
      _m_creaturesPage(_m_event, townType)
{
    assert(townType >= 0 && townType <= kNumTownTypes);
    addPage(_m_generalPage);
    addPage(_m_resourcesPage);
    addPage(_m_buildingsPage);
    addPage(_m_creaturesPage);
}

void TEditTownEventSheet::onEnableOK()
{
    control(IDOK).enable();
}

void TEditTownEventSheet::onDisableOK()
{
    control(IDOK).enable(false);
}

i32 TEditTownEventSheet::run()
{
    i32 result = Sheet::run();
    if (_m_generalPage.wasModified()) {
        _m_event.setName(_m_generalPage.getName());
        _m_event.setMessage(_m_generalPage.getMessage());
        _m_event.setBApplyToHuman(_m_generalPage.getBApplyToHuman());
        _m_event.setBApplyToComputer(_m_generalPage.getBApplyToComputer());
        _m_event.setFirstOccurence(_m_generalPage.getFirstOccurence());
        _m_event.setSubsequentInterval(_m_generalPage.getSubsequentInterval());
        for (u32 player = 0; player < kNumPlayers; player++)
            _m_event.setBApplyToPlayer(TPlayer(player), _m_generalPage.getBApplyToPlayer(TPlayer(player)));
    }
    if (_m_resourcesPage.wasModified())
        _m_event.setResourceQuantities(_m_resourcesPage.getResourceQuantities());
    if (_m_buildingsPage.wasModified())
        _m_event.setBuildMask(_m_buildingsPage.getBuildMask());
    if (_m_creaturesPage.wasModified())
        _m_event.setGeneratorBonuses(_m_creaturesPage.getGeneratorBonuses());
    return result;
}
