// The event property sheet: the general, guardians and contents pages over
// the event itself, which run() updates from the pages that changed.
#ifndef HOMM3_EDITOR_EVENTPROPSSHEET_H
#define HOMM3_EDITOR_EVENTPROPSSHEET_H

#include "fixed_ints.h"
#include "gameversion.h"
#include "Dialogs/Dialog.h"
#include "Editor/BlackBoxPropsContentsPage.h"
#include "Editor/EventPropsGeneralPage.h"
#include "Editor/Player.h"
#include "Editor/TreasurePropsGuardiansPage.h"

class TEvent;

class TEventPropsSheet : public dialogs::Sheet {
public:
    TEventPropsSheet(TEvent* pEvent, const TPlayerMask& playersPresent, EGameVersion mapVersion);

    i32 run() override;
    bool wasModified() const;

private:
    TEvent* _m_pEvent;
    TEventPropsGeneralPage _m_generalPage;
    TTreasurePropsGuardiansPage _m_guardiansPage;
    TBlackBoxPropsContentsPage _m_contentsPage;
};

#endif
