#ifndef HOMM3_ERA_TRAINER_WINDOW_H
#define HOMM3_ERA_TRAINER_WINDOW_H
#include "bridge.h"
#include "state.h"

class hero;
struct type_point;

namespace Era {
// An open TrainerX: whom it changes, and the command it is asking the script
// about.
class Trainer {
    const type_point* m_pointer;   // the clicked cell of the map, or NULL
    bool m_booked;                 // the question for a spell book has been asked

    bool advance();
    void look();
    void run();
    bool pick(const EditDialogResult& r,int row);

public:
    hero* who;          // NULL without one
    int player;         // -1 for a hero without an owner
    // The levels the two windows show, 0 while they are closed. The hero and
    // his commander get them when the window closes.
    int level;
    int commandLevel;
    EditDialog e;

    Trainer(const type_point* pointer);
    // Carries out one command with all its questions. "found" is the creature,
    // artifact, spell or skill of the picture that was clicked.
    void perform(int command,int index=-1,int found=-1);
    // The right-click text of the script for a number, shown below the picture.
    void explain(int command,int index,int value);
    // Words of the script for the windows: 0 for the main one, 1 for the other.
    void words(int index,EditDialogResult& r);
    // Returns true after real level-ups. The window stays open then.
    bool giveLevel();
    void giveCommandLevel();
};

void trainerWindow(Trainer& trainer);
bool ownsItem(const hero* h,int item);
// The spell at a place of a page, 0 to 17.
int trainerSpell(int page,int place);
}
#endif
