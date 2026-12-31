#ifndef HOMM3_ERA_DRAFT_H
#define HOMM3_ERA_DRAFT_H

namespace Era {
// A button that a rule adds while a screen is put together, see `ui:button`.
struct ScreenButton {
    char name[24], sprite[16], caption[160], hint[200], help[480];
    int x, y, width, height, key;
    // A widget of the hero screen that it hides, 0 for none.
    int covers;
    // Only there while the town menu has its place beside the town.
    bool beside;
};
// The screen of the running ScreenOpened, -1 while there is none.
int draftScreen();
ScreenButton* draftButton(int number);
int addDraft(const ScreenButton& one);
// A key that stands for the button of that name while Alt is held.
void addDraftKey(const char* button, int key);
}

#endif
