#ifndef HOMM3_ERA_DRAFT_H
#define HOMM3_ERA_DRAFT_H

#include "bridge.h"

namespace Era {
// A button that a rule adds while a screen is put together, see `ui:button`.
struct ScreenButton {
    ScreenControl item;
    int key;
};
// The screen of the running ScreenOpened, -1 while there is none.
int draftScreen();
ScreenButton* draftButton(int number);
int addDraft(const ScreenButton& one);
// A key that stands for the button of that name while Alt is held.
void addDraftKey(const char* button, int key);
}

#endif
