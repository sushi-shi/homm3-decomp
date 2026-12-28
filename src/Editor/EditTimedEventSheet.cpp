// The timed event property sheet. After it closes, run() stores what each
// page's OK changed into its copy of the event, which the caller reads with
// getEvent.
#include "Editor/common.h"

#include "Editor/EditTimedEventSheet.h"
#include "Editor/MapEditorText.h"
#include "Editor/ResourceQuantities.h"

TEditTimedEventSheet::TEditTimedEventSheet(const TPlayerMask& playersPresent, EGameVersion mapVersion,
                                           const TTimedEvent& event)
    : Sheet(kEditTimedEventSheetCaptionStr),
      _m_event(event),
      _m_generalPage(this, _m_event, playersPresent, mapVersion),
      _m_resourcesPage(_m_event)
{
    addPage(_m_generalPage);
    addPage(_m_resourcesPage);
}

void TEditTimedEventSheet::onEnableOK()
{
    control(IDOK).enable();
}

void TEditTimedEventSheet::onDisableOK()
{
    control(IDOK).enable(false);
}

i32 TEditTimedEventSheet::run()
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
    return result;
}
